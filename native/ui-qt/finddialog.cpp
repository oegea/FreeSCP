//---------------------------------------------------------------------------
// finddialog.cpp — see finddialog.h.
//
// The search runs on a worker thread (the engine call blocks); matches are handed to the dialog
// through a mutex-protected queue that a timer drains, so a search with very many results neither
// floods the event loop nor blocks the worker.
//---------------------------------------------------------------------------
#include "finddialog.h"
#include "editmask.h"
#include "history.h"
#include "filepanel.h"
#include "uicommon.h"
#include "enginebridge.h"

#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QGroupBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace {

struct SearchState
{
  std::mutex mtx;
  std::vector<engine::FoundFile> pending;   // found, not yet shown
  std::string currentDir;
  std::string error;
  bool done = false;
  std::atomic<bool> cancel{false};
};

const int kMaxShown = 50000;   // rows the table will hold; the search itself continues counting

} // namespace

void showFindDialog(QWidget * parent, const FindContext & ctx, const QString & autoMask)
{
  QDialog d(parent);
  d.setWindowTitle(ctx.remote ? T("Find Files \xE2\x80\x94 remote") : T("Find Files \xE2\x80\x94 local"));
  d.resize(760, 480);
  auto * lay = new QVBoxLayout(&d);

  // WinSCP's arrangement: the filter, the results, the buttons in a column on the right, the state at the bottom
  auto * body = new QGridLayout; lay->addLayout(body, 1); body->setColumnStretch(0, 1); body->setRowStretch(1, 1);
  auto * filterBox = new QGroupBox(T("Filter")); auto * form = new QGridLayout(filterBox);
  auto * mask = new QLineEdit(autoMask.isEmpty() ? QStringLiteral("*") : autoMask);
  mask->setToolTip(T("File mask, for example:  *.txt    *.log; *.tmp    *.jpg | thumb*    *>1M"));
  auto * dirEdit = new QLineEdit(ctx.startDir);
  auto * lMask = new QLabel(T("File &mask:")); lMask->setBuddy(mask); auto * lDir = new QLabel(T("Sear&ch in:")); lDir->setBuddy(dirEdit);
  form->addWidget(lMask, 0, 0); { mask->setObjectName("mask"); auto * row = new QHBoxLayout; row->addWidget(history::dropDown(nullptr, mask, history::Mask), 1); row->addWidget(editMaskButton(mask)); form->addLayout(row, 1, 0); } form->addWidget(lDir, 2, 0); form->addWidget(history::dropDown(nullptr, dirEdit, ctx.remote ? history::RemoteDirectory : history::LocalDirectory), 3, 0);
  body->addWidget(filterBox, 0, 0);

  auto * table = new QTableView;
  auto * model = new QStandardItemModel(0, 4, &d);
  model->setHorizontalHeaderLabels({ T("Name"), T("Directory"), T("Size"), T("Date modified") });
  table->setModel(model);
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->verticalHeader()->setVisible(false);
  table->verticalHeader()->setDefaultSectionSize(20);
  table->setShowGrid(false);
  table->horizontalHeader()->setStretchLastSection(true);
  table->setColumnWidth(0, 200); table->setColumnWidth(1, 180); table->setColumnWidth(2, 80);
  body->addWidget(table, 1, 0);
  table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);

  auto * status = new QLabel(T("Enter a file mask and press Start."));
  status->setTextFormat(Qt::PlainText);
  lay->addWidget(status);

  auto * startBtn = new QPushButton(T("&Start")); startBtn->setDefault(true);
  auto * focusBtn = new QPushButton(T("&Focus")); focusBtn->setEnabled(false);
  focusBtn->setToolTip(T("Show the selected file in the panel"));
  auto * editBtn = new QPushButton(T("&Edit")); auto * downBtn = new QPushButton(T("&Download\xE2\x80\xA6")); auto * delBtn = new QPushButton(T("De&lete"));
  auto * copyBtn = new QPushButton(T("Copy &Results")); copyBtn->setEnabled(false);
  auto * closeBtn = new QPushButton(T("Close"));
  auto * topBtns = new QVBoxLayout; topBtns->addSpacing(16); topBtns->addWidget(startBtn); topBtns->addWidget(closeBtn);
  auto * helpBtn = new QPushButton; topBtns->addWidget(helpBtn); helpbutton::attach(d, "findfiles", helpBtn);
  topBtns->addStretch(1);
  auto * sideBtns = new QVBoxLayout;
  for (QPushButton * b : { focusBtn, editBtn, downBtn, delBtn }) sideBtns->addWidget(b);
  sideBtns->addStretch(1); sideBtns->addWidget(copyBtn);
  body->addLayout(topBtns, 0, 1); body->addLayout(sideBtns, 1, 1);
  for (QPushButton * b : { editBtn, downBtn, delBtn }) { b->setEnabled(false); b->setVisible(bool(ctx.act)); }
  downBtn->setVisible(ctx.act && ctx.canDownload);
  FindContext::Action action = FindContext::Edit; QString actDir, actName;

  std::shared_ptr<SearchState> state;
  std::thread worker;
  bool running = false, holding = false;
  qint64 total = 0;
  std::vector<engine::FoundFile> shown;   // row -> file
  QTimer poll(&d);
  poll.setInterval(80);

  auto finishWorker = [&] {
    if (worker.joinable()) worker.join();
    if (holding) { holding = false; if (ctx.release) ctx.release(); }
    running = false;
    startBtn->setText(T("&Start"));
    mask->setEnabled(true); if (auto * b = d.findChild<QPushButton *>("maskEdit")) b->setEnabled(true); dirEdit->setEnabled(true);
  };

  auto drain = [&] {
    if (!state) return;
    std::vector<engine::FoundFile> batch; std::string cur, err; bool done;
    {
      std::lock_guard<std::mutex> lk(state->mtx);
      batch.swap(state->pending); cur = state->currentDir; done = state->done; err = state->error;
    }
    for (const engine::FoundFile & f : batch)
    {
      ++total;
      if ((int)shown.size() >= kMaxShown) continue;
      QList<QStandardItem *> row;
      auto * nameItem = new QStandardItem(u8(f.name) + (f.isDir ? "/" : ""));
      row << nameItem;
      {
        // relative to where the search started, as in WinSCP
        const QString top = dirEdit->text().trimmed(), dir = u8(f.dir), base = top.endsWith('/') ? top : top + "/";
        auto * where = new QStandardItem(dir == top || dir + "/" == base ? QString("./") : dir.startsWith(base) ? "./" + dir.mid(base.size()) + "/" : dir);
        where->setToolTip(plainTip(dir)); row << where;
      }
      auto * sz = new QStandardItem(f.isDir ? QString() : u8(engine::formatPanelSize(f.size)));
      sz->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
      row << sz << new QStandardItem(formatPanelTime(f.mtimeSecs, f.mtimeHasSeconds));
      model->appendRow(row);
      shown.push_back(f);
    }
    copyBtn->setEnabled(!shown.empty());
    if (!done)
    {
      status->setText(T("%1 found \xE2\x80\x94 searching %2", total, u8(cur)));
      return;
    }
    // finished
    poll.stop();
    const bool stopped = state->cancel.load();
    finishWorker();
    QString msg = stopped ? T("%1 file(s) found (search stopped)", translate::number(total)) : T("%1 file(s) found", translate::number(total));
    if ((int)shown.size() < total) msg += " \xE2\x80\x94 " + T("showing the first %1", shown.size());
    if (!err.empty()) msg += " \xE2\x80\x94 " + u8(err).section('\n', 0, 0);
    status->setText(msg);
    if (model->rowCount() > 0 && !table->currentIndex().isValid()) table->selectRow(0);
    if (model->rowCount() > 0) table->setFocus(); else { mask->setFocus(); mask->selectAll(); }
    if (!autoMask.isEmpty())
    {
      // scripted: report and leave
      fprintf(stdout, "[find] %lld result(s)%s\n", (long long)total, err.empty() ? "" : " (with an error)");
      if (!err.empty()) fprintf(stdout, "[find] error: %s\n", err.c_str());
      for (const engine::FoundFile & f : shown) fprintf(stdout, "  %s\n", f.path.c_str());
      fflush(stdout);
      const QString dir = qEnvironmentVariable("WINSCP_DIALOG_SHOTS");
      if (!dir.isEmpty()) d.grab().save(dir + "/find.png");
      if (!qEnvironmentVariableIsEmpty("WINSCP_FIND_FOCUS") && !shown.empty() && ctx.focus)
        ctx.focus(u8(shown[0].dir), u8(shown[0].name));
      d.accept();
    }
  };
  QObject::connect(&poll, &QTimer::timeout, &d, drain);

  auto start = [&] {
    if (running) return;
    const std::string m = s8(mask->text().trimmed().isEmpty() ? QStringLiteral("*") : mask->text().trimmed());
    std::string why;
    if (!engine::validateFileMask(m, &why)) { status->setText(T("The file mask is not valid: %1", u8(why).section('\n', 0, 0))); if (!autoMask.isEmpty()) { fprintf(stdout, "[find] invalid mask\n"); fflush(stdout); QTimer::singleShot(0, &d, &QDialog::reject); } return; }
    if (ctx.remote)
    {
      if (ctx.acquire && !ctx.acquire()) { status->setText(T("The session is busy with a transfer \xE2\x80\x94 try again when it has finished.")); return; }
      holding = true;
    }
    history::remember(history::Mask, u8(m)); history::remember(ctx.remote ? history::RemoteDirectory : history::LocalDirectory, dirEdit->text().trimmed());
    model->removeRows(0, model->rowCount());
    shown.clear(); total = 0;
    focusBtn->setEnabled(false); copyBtn->setEnabled(false);
    state = std::make_shared<SearchState>();
    running = true;
    startBtn->setText(T("&Stop"));
    mask->setEnabled(false); if (auto * b = d.findChild<QPushButton *>("maskEdit")) b->setEnabled(false); dirEdit->setEnabled(false);
    status->setText(T("Searching\xE2\x80\xA6"));
    const std::string dir = s8(dirEdit->text().trimmed());
    const bool remote = ctx.remote;
    std::shared_ptr<SearchState> st = state;
    worker = std::thread([st, dir, m, remote] {
      auto onFound = [st](const engine::FoundFile & f) -> bool {
        std::lock_guard<std::mutex> lk(st->mtx); st->pending.push_back(f); return st->cancel.load();
      };
      auto onDir = [st](const std::string & cur) -> bool {
        std::lock_guard<std::mutex> lk(st->mtx); st->currentDir = cur; return st->cancel.load();
      };
      std::string err;
      if (remote) engine::remoteFind(dir, m, onFound, onDir, &err);
      else engine::localFind(dir, m, onFound, onDir, &err);
      std::lock_guard<std::mutex> lk(st->mtx);
      st->error = err; st->done = true;
    });
    poll.start();
  };
  auto stop = [&] { if (state) state->cancel.store(true); status->setText(T("Stopping\xE2\x80\xA6")); };

  QObject::connect(startBtn, &QPushButton::clicked, &d, [&] { if (running) stop(); else start(); });
  // Enter: Start, from the two fields (it is the default button - a second connection stopped the search it had just started); on a file of the
  // list, Focus
  auto syncDefault = [=] { if (table->hasFocus() && focusBtn->isEnabled()) focusBtn->setDefault(true); else if (mask->hasFocus() || dirEdit->hasFocus()) startBtn->setDefault(true); };
  QObject::connect(qApp, &QApplication::focusChanged, &d, syncDefault);
  QObject::connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, &d,
                   [&] {
                     const auto rows = table->selectionModel()->selectedRows();
                     const bool one = rows.size() == 1, file = one && !shown[(size_t)rows.first().row()].isDir;
                     focusBtn->setEnabled(one && bool(ctx.focus)); editBtn->setEnabled(file); downBtn->setEnabled(one); delBtn->setEnabled(one); syncDefault(); });
  auto doAct = [&](FindContext::Action what) {
    const auto rows = table->selectionModel()->selectedRows();
    if (rows.size() != 1) return;
    const engine::FoundFile f = shown[(size_t)rows.first().row()];
    if (running) { stop(); while (running) { QApplication::processEvents(QEventLoop::AllEvents, 50); drain(); } }
    action = what; actDir = u8(f.dir); actName = u8(f.name);
    d.accept();
  };
  QObject::connect(editBtn, &QPushButton::clicked, &d, [&] { doAct(FindContext::Edit); });
  QObject::connect(downBtn, &QPushButton::clicked, &d, [&] { doAct(FindContext::Download); });
  QObject::connect(delBtn, &QPushButton::clicked, &d, [&] { doAct(FindContext::Delete); });
  auto doFocus = [&] {
    const auto rows = table->selectionModel()->selectedRows();
    if (rows.size() != 1 || !ctx.focus) return;
    const engine::FoundFile f = shown[(size_t)rows.first().row()];
    if (running) { stop(); while (running) { QApplication::processEvents(QEventLoop::AllEvents, 50); drain(); } }
    ctx.focus(u8(f.dir), u8(f.name));
    d.accept();
  };
  QObject::connect(focusBtn, &QPushButton::clicked, &d, doFocus);
  QObject::connect(table, &QTableView::doubleClicked, &d, [&](const QModelIndex &) { doFocus(); });
  QObject::connect(copyBtn, &QPushButton::clicked, &d, [&] {
    QStringList paths;
    const auto rows = table->selectionModel()->selectedRows();
    if (rows.size() > 1) for (const QModelIndex & ix : rows) paths << u8(shown[(size_t)ix.row()].path);
    else for (const engine::FoundFile & f : shown) paths << u8(f.path);
    QApplication::clipboard()->setText(paths.join("\n"));
    status->setText(T("Copied %1 path(s) to the clipboard", paths.size()));
  });
  QObject::connect(closeBtn, &QPushButton::clicked, &d, &QDialog::reject);

  if (!autoMask.isEmpty()) QTimer::singleShot(0, &d, start);
  d.exec();

  // leaving with a search still running: stop it and wait (the engine returns at its next callback)
  if (state) state->cancel.store(true);
  poll.stop();
  finishWorker();
  if (!autoMask.isEmpty() && !shown.empty() && !qEnvironmentVariableIsEmpty("WINSCP_FIND_ACT"))      // scripted: edit | download | delete | delete! (confirmed)
  {
    const QString w = qEnvironmentVariable("WINSCP_FIND_ACT");
    action = w.startsWith("delete") ? FindContext::Delete : w == "download" ? FindContext::Download : FindContext::Edit;
    actDir = u8(shown[0].dir); actName = u8(shown[0].name);
  }
  if (!actName.isEmpty() && ctx.act) ctx.act(action, actDir, actName);
}
