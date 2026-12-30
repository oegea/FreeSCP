//---------------------------------------------------------------------------
// syncdialog.cpp — see syncdialog.h. Layout and wording: source/forms/FullSynchronize.dfm and
// SynchronizeChecklist.dfm / .cpp.
//---------------------------------------------------------------------------
#include "syncdialog.h"
#include "history.h"
#include "filepanel.h"
#include "icons.h"
#include "transferdialog.h"
#include "uicommon.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QSettings>
#include <QTreeWidget>
#include <QVBoxLayout>

void loadSyncOptions(SyncRequest & rq)
{
  QSettings s; s.beginGroup("synchronize");
  if (!s.value("saved", false).toBool()) return;
  engine::SyncOptions & o = rq.options;
  o.mode = qBound(0, s.value("mode", 0).toInt(), 2);
  o.del = s.value("delete", false).toBool(); o.existingOnly = s.value("existingOnly", false).toBool();
  o.byTime = s.value("byTime", true).toBool(); o.bySize = s.value("bySize", false).toBool();
  o.byChecksum = s.value("byChecksum", false).toBool(); o.caseSensitive = s.value("caseSensitive", false).toBool();
  rq.preview = s.value("preview", true).toBool();
}
static void saveSyncOptions(const SyncRequest & rq)
{
  const engine::SyncOptions & o = rq.options;
  QSettings s; s.beginGroup("synchronize");
  s.setValue("saved", true); s.setValue("mode", o.mode); s.setValue("delete", o.del); s.setValue("existingOnly", o.existingOnly);
  s.setValue("byTime", o.byTime); s.setValue("bySize", o.bySize); s.setValue("byChecksum", o.byChecksum);
  s.setValue("caseSensitive", o.caseSensitive); s.setValue("preview", rq.preview);
}

bool showSynchronizeDialog(QWidget * parent, SyncRequest & rq, bool timestamps, bool checksum)
{
  QDialog d(parent);
  d.setWindowTitle(T("Synchronize"));
  auto * lay = new QVBoxLayout(&d);

  auto * dirBox = new QGroupBox(T("Directories")); auto * dirGrid = new QGridLayout(dirBox);
  auto * edLocal = new QLineEdit(rq.local); edLocal->setObjectName("localDir"); edLocal->setMinimumWidth(360);
  auto * edRemote = new QLineEdit(rq.remote); edRemote->setObjectName("remoteDir");
  auto * browse = new QPushButton(T("B&rowse\xE2\x80\xA6")); browse->setAutoDefault(false);
  auto * lLocal = new QLabel(T("&Local directory:")); lLocal->setBuddy(edLocal);
  auto * lRemote = new QLabel(T("&Remote directory:")); lRemote->setBuddy(edRemote);
  dirGrid->addWidget(lLocal, 0, 0); dirGrid->addWidget(history::dropDown(&d, edLocal, history::LocalDirectory), 1, 0); dirGrid->addWidget(browse, 1, 1);
  dirGrid->addWidget(lRemote, 2, 0); dirGrid->addWidget(history::dropDown(&d, edRemote, history::RemoteDirectory), 3, 0, 1, 2);
  lay->addWidget(dirBox);
  QObject::connect(browse, &QPushButton::clicked, &d, [&] {
    const QString f = QFileDialog::getExistingDirectory(&d, T("Select local directory"), edLocal->text()); if (!f.isEmpty()) edLocal->setText(f); });

  auto radios = [&](const QString & title, std::initializer_list<QPair<QString, const char *>> choices) {
    auto * box = new QGroupBox(title); auto * row = new QHBoxLayout(box); QList<QRadioButton *> r;
    for (const auto & c : choices) { auto * b = new QRadioButton(c.first); b->setObjectName(c.second); row->addWidget(b, 1); r << b; }
    lay->addWidget(box);
    return r;
  };
  const QList<QRadioButton *> dir = radios(T("Direction/Target directory"), { { T("&Both"), "both" }, { T("Re&mote"), "remote" }, { T("Lo&cal"), "local" } });
  const QList<QRadioButton *> mode = radios(T("Mode"), { { T("Synchronize &files"), "files" }, { T("Mirror fil&es"), "mirror" }, { T("Synchronize &timestamps"), "timestamps" } });
  dir[rq.options.direction == 2 ? 0 : rq.options.direction == 1 ? 2 : 1]->setChecked(true);
  mode[(rq.options.mode == 2 && !timestamps) ? 0 : rq.options.mode]->setChecked(true);

  auto check = [](const QString & text, const char * name, bool on) { auto * c = new QCheckBox(text); c->setObjectName(name); c->setChecked(on); return c; };
  auto * optBox = new QGroupBox(T("Synchronize options")); auto * optLay = new QVBoxLayout(optBox);
  auto * cbDelete = check(T("&Delete files"), "delete", rq.options.del);
  auto * cbPreview = check(T("&Preview changes"), "preview", rq.preview);
  auto * cbExisting = check(T("E&xisting files only"), "existingOnly", rq.options.existingOnly);
  // (only for the directories it is selected in, and never kept for the next time: what is selected then is something else)
  auto * cbSelected = check(T("Selected files o&nly"), "selectedOnly", false);
  optLay->addWidget(cbDelete); optLay->addWidget(cbPreview); optLay->addWidget(cbSelected); optLay->addWidget(cbExisting); optLay->addStretch(1);
  auto * cmpBox = new QGroupBox(T("Comparison criteria")); auto * cmpLay = new QVBoxLayout(cmpBox);
  auto * cbTime = check(T("Modification t&ime"), "byTime", rq.options.byTime);
  auto * cbSize = check(T("File si&ze"), "bySize", rq.options.bySize);
  auto * cbSum = check(T("C&hecksum"), "byChecksum", rq.options.byChecksum && checksum);
  auto * cbCase = check(T("Case se&nsitive"), "caseSensitive", rq.options.caseSensitive);
  cmpLay->addWidget(cbTime); cmpLay->addWidget(cbSize); cmpLay->addWidget(cbSum); cmpLay->addWidget(cbCase); cmpLay->addStretch(1);
  if (!checksum) cbSum->setToolTip(T("The server cannot calculate checksums."));
  auto * two = new QHBoxLayout; two->addWidget(optBox, 1); two->addWidget(cmpBox, 1); lay->addLayout(two);
  auto * cbSave = check(T("&Use same options next time"), "saveOptions", false);
  lay->addWidget(cbSave);
  // for this synchronization; what it cannot use depends on the direction (TFullSynchronizeDialog::ActualCopyParamAttrs)
  using Side = engine::TransferSide;
  const int limits[3] = { engine::transferLimits(Side::Any), engine::transferLimits(Side::Upload), engine::transferLimits(Side::Download) };
  auto * transfer = new TransferChoice(&d, false, [=] {
    return (mode[2]->isChecked() ? engine::tlMaskOnly : limits[dir[0]->isChecked() ? 0 : dir[1]->isChecked() ? 1 : 2])
           | (cbTime->isChecked() ? engine::tlNoTime : 0) | engine::tlNoNewerOnly; });
  lay->addWidget(transfer->box());

  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  for (QPushButton * b : transfer->buttons()) bb->addButton(b, QDialogButtonBox::ResetRole);
  lay->addWidget(bb);

  // TFullSynchronizeDialog::UpdateControls
  auto sync = [&] {
    const bool both = dir[0]->isChecked();
    if (both && mode[1]->isChecked()) mode[0]->setChecked(true);
    const bool times = mode[2]->isChecked();
    if (times) { cbExisting->setChecked(true); cbDelete->setChecked(false); cbTime->setChecked(true); cbSum->setChecked(false); }
    if (both) { cbTime->setChecked(true); cbSize->setChecked(false); cbSum->setChecked(false); cbDelete->setChecked(false); }
    mode[1]->setEnabled(!both); mode[2]->setEnabled(timestamps);
    cbDelete->setEnabled(!both && !times); cbExisting->setEnabled(!times);
    cbTime->setEnabled(!both && !times); cbSize->setEnabled(!both); cbSum->setEnabled(checksum && !both && !times);
    cbSize->setText(times ? T("Same si&ze only") : T("File si&ze"));
    const bool here = !rq.options.selected.empty() && edLocal->text().trimmed() == rq.local && edRemote->text().trimmed() == rq.remote;
    cbSelected->setEnabled(here); if (!here) cbSelected->setChecked(false);
    transfer->refresh();
    bb->button(QDialogButtonBox::Ok)->setEnabled(!edLocal->text().trimmed().isEmpty() && !edRemote->text().trimmed().isEmpty());
  };
  for (QRadioButton * r : dir + mode) QObject::connect(r, &QRadioButton::toggled, &d, sync);
  QObject::connect(cbTime, &QCheckBox::toggled, &d, sync);
  for (QLineEdit * e : { edLocal, edRemote }) QObject::connect(e, &QLineEdit::textChanged, &d, sync);
  sync();
  auto criteria = [&] { return dir[0]->isChecked() || mode[2]->isChecked() || cbTime->isChecked() || cbSize->isChecked() || cbSum->isChecked(); };
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    // Without any criterion only missing files are found. Mirroring that way is what WinSCP does; say it.
    if (!criteria() && appMessage(&d, T("Synchronize"), T("No comparison criterion is selected: files that exist on both sides are not compared, only missing ones are "
                                  "synchronized.\n\nContinue?"), QMessageBox::Ok | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Ok) return;
    d.accept();
  });
  if (execDialog(d, "synchronize") != QDialog::Accepted) return false;
  rq.local = edLocal->text().trimmed(); rq.remote = edRemote->text().trimmed();
  engine::SyncOptions & o = rq.options;
  o.direction = dir[0]->isChecked() ? 2 : dir[2]->isChecked() ? 1 : 0;
  o.mode = mode[2]->isChecked() ? 2 : mode[1]->isChecked() ? 1 : 0;
  o.del = cbDelete->isChecked(); o.existingOnly = cbExisting->isChecked();
  o.byTime = cbTime->isChecked(); o.bySize = cbSize->isChecked(); o.byChecksum = cbSum->isChecked(); o.caseSensitive = cbCase->isChecked();
  o.selectedOnly = cbSelected->isChecked();
  rq.preview = cbPreview->isChecked(); rq.transfer = transfer->settings();
  if (cbSave->isChecked()) saveSyncOptions(rq);
  return true;
}

//--- the checklist ---------------------------------------------------------------
namespace {
typedef engine::SyncItem I;
const char * const kKindIcon[] = { "", "syncupnew", "syncdownnew", "syncup", "syncdown", "syncdelremote", "syncdellocal" };
const char * const kKindText[] = { "", TN("Upload new local file"), TN("Download new remote file"), TN("Upload updated local file"),
                                   TN("Download updated remote file"), TN("Delete obsolete remote file"), TN("Delete obsolete local file") };
QString when(const I::Side & s) { return formatPanelTime(s.mtimeSecs, s.secondsKnown); }
} // namespace

bool showSynchronizeChecklist(QWidget * parent, std::vector<I> items)
{
  QDialog d(parent);
  d.setWindowTitle(T("Synchronization checklist"));
  d.resize(1060, 520);
  auto * outer = new QVBoxLayout(&d);
  auto * row = new QHBoxLayout; outer->addLayout(row, 1);
  auto * list = new QTreeWidget; list->setObjectName("checklist");
  list->setRootIsDecorated(false); list->setUniformRowHeights(true); list->setSelectionMode(QAbstractItemView::ExtendedSelection);
  list->setHeaderLabels({ T("Name"), T("Local directory"), T("Size"), T("Date modified"), "", T("Remote directory"), T("Size"), T("Date modified") });
  { const int w[] = { 170, 110, 75, 150, 34, 120, 75, 150 }; for (int i = 0; i < 8; ++i) list->setColumnWidth(i, columnFor(list, list->headerItem()->text(i), w[i])); }
  list->headerItem()->setTextAlignment(2, Qt::AlignRight); list->headerItem()->setTextAlignment(6, Qt::AlignRight);
  row->addWidget(list, 1);

  bool filling = false;
  auto show = [&](QTreeWidgetItem * it, const I & i) {
    filling = true;
    const bool noLocal = i.kind == I::DeleteRemote, noRemote = i.kind == I::DeleteLocal;
    const QString base = u8(i.name).section('/', -1);
    it->setText(0, base + (i.isDir ? "/" : ""));
    it->setCheckState(0, i.checked ? Qt::Checked : Qt::Unchecked);
    auto side = [&](int c, const I::Side & s, bool nothing, bool isNew) {
      it->setText(c, nothing ? QString() : s.dir.empty() ? QString("./") : "./" + u8(s.dir) + "/");
      it->setText(c + 1, (nothing || isNew || i.isDir) ? QString() : u8(engine::formatPanelSize(s.size)));
      it->setText(c + 2, (nothing || isNew) ? QString() : when(s));
      it->setTextAlignment(c + 1, Qt::AlignRight | Qt::AlignVCenter);
    };
    side(1, i.local, noLocal, i.kind == I::DownloadNew); side(5, i.remote, noRemote, i.kind == I::UploadNew);
    it->setIcon(4, appIcon(kKindIcon[i.kind])); it->setToolTip(4, T(kKindText[i.kind]));
    filling = false;
  };
  for (size_t n = 0; n < items.size(); ++n)
  { auto * it = new QTreeWidgetItem(list); it->setData(0, Qt::UserRole, (int)n); show(it, items[n]); }
  auto itemOf = [&](QTreeWidgetItem * it) -> I & { return items[(size_t)it->data(0, Qt::UserRole).toInt()]; };

  auto * side = new QVBoxLayout; row->addLayout(side);
  auto button = [&](const QString & text) { auto * b = new QPushButton(text); b->setAutoDefault(false); b->setMinimumWidth(110); side->addWidget(b); return b; };
  auto * ok = button(T("OK")); ok->setDefault(true); ok->setObjectName("dialogOk");
  auto * cancel = button(T("Cancel")); side->addSpacing(24);
  auto * bCheck = button(T("Chec&k")); auto * bUncheck = button(T("&Uncheck"));
  auto * bAll = button(T("Check &All")); auto * bNone = button(T("U&ncheck All")); side->addSpacing(24);
  auto * bReverse = button(T("&Reverse")); side->addStretch(1);

  // The status bar: all, then each kind of change - what is checked of what there is
  auto * status = new QHBoxLayout; QList<QLabel *> icons, texts;
  for (int k = 0; k <= 6; ++k)
  {
    auto * ic = new QLabel; ic->setPixmap(appIcon(k == 0 ? "sync" : kKindIcon[k]).pixmap(16, 16)); ic->setToolTip(k == 0 ? T("All") : T(kKindText[k]));
    auto * tx = new QLabel; tx->setToolTip(ic->toolTip());
    status->addWidget(ic); status->addWidget(tx, 1); icons << ic; texts << tx;
  }
  outer->addLayout(status);
  auto update = [&] {
    int n[7] = {}, c[7] = {}; qint64 bytes[7] = {};
    for (const I & i : items)
    {
      const bool del = i.kind == I::DeleteLocal || i.kind == I::DeleteRemote;
      const qint64 size = del ? 0 : (i.kind == I::UploadNew || i.kind == I::UploadUpdate) ? i.local.size : i.remote.size;
      for (int k : { 0, (int)i.kind }) { ++n[k]; if (i.checked) { ++c[k]; bytes[k] += size; } }
    }
    for (int k = 0; k <= 6; ++k)
      texts[k]->setText(n[k] == 0 ? T("N/A") : bytes[k] > 0 ? T("%L1 of %L2 (%3)", c[k], n[k], u8(engine::formatSize(bytes[k]))) : T("%L1 of %L2", c[k], n[k]));
    ok->setEnabled(c[0] > 0);
    bAll->setEnabled(c[0] < n[0]); bNone->setEnabled(c[0] > 0);
    bool anyOn = false, anyOff = false; const auto sel = list->selectedItems();
    for (QTreeWidgetItem * it : sel) (itemOf(it).checked ? anyOn : anyOff) = true;
    bCheck->setEnabled(anyOff); bUncheck->setEnabled(anyOn); bReverse->setEnabled(!sel.isEmpty());
  };
  auto set = [&](const QList<QTreeWidgetItem *> & which, bool on) {
    for (QTreeWidgetItem * it : which) { I & i = itemOf(it); i = engine::synchronizeSet(i.index, on); show(it, i); }
    update();
  };
  auto everything = [&] { QList<QTreeWidgetItem *> r; for (int i = 0; i < list->topLevelItemCount(); ++i) r << list->topLevelItem(i); return r; };
  auto reverse = [&](const QList<QTreeWidgetItem *> & which) {
    for (QTreeWidgetItem * it : which) { I & i = itemOf(it); i = engine::synchronizeSet(i.index, i.checked, true); show(it, i); }
    update();
  };
  QObject::connect(list, &QTreeWidget::itemChanged, &d, [&](QTreeWidgetItem * it, int c) {
    if (filling || c != 0) return;
    I & i = itemOf(it); i = engine::synchronizeSet(i.index, it->checkState(0) == Qt::Checked); update(); });
  QObject::connect(list, &QTreeWidget::itemClicked, &d, [&](QTreeWidgetItem * it, int c) { if (c == 4) reverse({ it }); });      // "Click to reverse"
  QObject::connect(list, &QTreeWidget::itemSelectionChanged, &d, update);
  QObject::connect(bCheck, &QPushButton::clicked, &d, [&] { set(list->selectedItems(), true); });
  QObject::connect(bUncheck, &QPushButton::clicked, &d, [&] { set(list->selectedItems(), false); });
  QObject::connect(bAll, &QPushButton::clicked, &d, [&] { set(everything(), true); });
  QObject::connect(bNone, &QPushButton::clicked, &d, [&] { set(everything(), false); });
  QObject::connect(bReverse, &QPushButton::clicked, &d, [&] { reverse(list->selectedItems()); });
  QObject::connect(ok, &QPushButton::clicked, &d, &QDialog::accept);
  QObject::connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
  list->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(list, &QWidget::customContextMenuRequested, &d, [&](const QPoint & at) {
    QMenu m;
    for (QPushButton * b : { bCheck, bUncheck, bReverse }) m.addAction(b->text(), b, [b] { b->click(); })->setEnabled(b->isEnabled());
    m.exec(list->viewport()->mapToGlobal(at)); });
  update();

  // Scripted runs: WINSCP_CHECKLIST="uncheck|<name>;reverse|<name>;none;all", then what the list shows
  if (uiScripted())
  {
    for (const QString & step : qEnvironmentVariable("WINSCP_CHECKLIST").split(';', Qt::SkipEmptyParts))
    {
      const QString what = step.section('|', 0, 0), name = step.section('|', 1); QList<QTreeWidgetItem *> which;
      for (QTreeWidgetItem * it : everything()) if (u8(itemOf(it).name) == name) which << it;
      if (what == "all") set(everything(), true); else if (what == "none") set(everything(), false);
      else if (what == "check") set(which, true); else if (what == "uncheck") set(which, false); else if (what == "reverse") reverse(which);
    }
    for (const I & i : items) fprintf(stdout, "[checklist] %s %s: %s\n", i.checked ? "x" : "-", kKindText[i.kind], i.name.c_str());
    fprintf(stdout, "[checklist] total %s\n", texts[0]->text().toUtf8().constData()); fflush(stdout);
  }
  return execDialog(d, "checklist") == QDialog::Accepted;
}
