//---------------------------------------------------------------------------
// console.cpp - see console.h
//---------------------------------------------------------------------------
#include "console.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QEventLoop>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "enginebridge.h"
#include "history.h"
#include "icons.h"
#include "uicommon.h"

namespace
{
const char * const kRemoteHistory = "Commands", * const kLocalHistory = "LocalCommands";      // (WinSCP's names)
const int kLineLength = 10000, kLines = 100000;     // a longer line goes on in the next one; the beginning of a longer output is forgotten

// The command that runs: its thread, and the window
struct Run
{
  std::atomic<bool> cancel{false}, ended{false};
  std::mutex mtx; QStringList lines;
  engine::ConsoleResult result;
};
std::shared_ptr<Run> current;
bool closeToo = false;

struct Window : QDialog
{
  using QDialog::QDialog;
  // Escape and the close button: of the command first, then of the window
  std::function<bool()> cancelled;
  void reject() override { if (!cancelled || !cancelled()) QDialog::reject(); }
  std::function<void()> resized;            // the directory is shortened to the room there is
protected:
  void resizeEvent(QResizeEvent * ev) override { QDialog::resizeEvent(ev); if (resized) resized(); }
};

QComboBox * historyBox(const char * key)
{
  auto * box = new QComboBox; box->setEditable(true); box->setInsertPolicy(QComboBox::NoInsert); box->setCompleter(nullptr);
  box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); box->setMinimumContentsLength(20);
  box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed); box->setMaxVisibleItems(16);
  box->addItems(history::list(key)); box->setCurrentIndex(-1); box->clearEditText();
  return box;
}
void remember(QComboBox * box, const char * key, const QString & command)
{
  if (!console::forHistory(command)) return;
  history::remember(key, command);
  const QString text = box->currentText();
  box->clear(); box->addItems(history::list(key)); box->setCurrentIndex(-1); box->setEditText(text);
}
}

bool console::running() { return current != nullptr; }
void console::stop() { if (current) { closeToo = true; current->cancel = true; } }

console::Outcome console::show(QWidget * parent, const QString & command, const Host & host)
{
  Outcome outcome; outcome.directory = host.directory;
  bool lost = false;
  closeToo = false;

  Window d(parent); d.setModal(true); d.setWindowTitle(T("Console"));
  auto * outer = new QVBoxLayout(&d); outer->setContentsMargins(0, 0, 0, 0); outer->setSpacing(0);
  auto * head = new QWidget; auto * grid = new QGridLayout(head); grid->setColumnStretch(2, 1); grid->setContentsMargins(12, 8, 8, 8);
  auto * picture = new QLabel; picture->setPixmap(appIcon("terminal").pixmap(32, 32)); grid->addWidget(picture, 0, 0, 3, 1, Qt::AlignTop);
  auto * box = historyBox(kRemoteHistory); box->setObjectName("command"); QLineEdit * edit = box->lineEdit(); edit->setObjectName("commandEdit");
  auto * label = new QLabel(T("Enter &command:")); label->setBuddy(box);
  auto * execute = new QPushButton(T("&Execute")); execute->setObjectName("execute"); execute->setDefault(true);
  auto * close = new QPushButton(T("Close")); close->setObjectName("close"); close->setAutoDefault(false);
  grid->addWidget(label, 0, 1); grid->addWidget(box, 0, 2); grid->addWidget(execute, 0, 3); grid->addWidget(close, 0, 4);
  auto * help = new QPushButton; grid->addWidget(help, 0, 5); helpbutton::attach(d, "console", help);
  auto * hint = new QLabel(T("Do not execute commands that require user-input or data transfer")); hint->setWordWrap(true); grid->addWidget(hint, 1, 1, 1, 5);
  auto * where = new QLabel; where->setTextFormat(Qt::PlainText); where->setObjectName("directory"); where->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  grid->addWidget(new QLabel(T("Current directory:")), 2, 1); grid->addWidget(where, 2, 2, 1, 4);
  outer->addWidget(head);
  // WinSCP's colors, in both themes
  auto * memo = new QPlainTextEdit; memo->setObjectName("output"); memo->setReadOnly(true); memo->setLineWrapMode(QPlainTextEdit::NoWrap); memo->setUndoRedoEnabled(false);
  memo->setMaximumBlockCount(kLines); memo->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont)); memo->setFrameShape(QFrame::NoFrame); memo->setTabChangesFocus(true);
  QPalette colors = memo->palette(); colors.setColor(QPalette::Base, Qt::black); colors.setColor(QPalette::Text, QColor(0xBB, 0xBB, 0xBB)); memo->setPalette(colors);
  outer->addWidget(memo, 1);
  d.setMinimumSize(420, 250);
  const QSize size = QSettings().value("console/size").toSize(); d.resize(size.isValid() ? size : QSize(640, 420));

  auto add = [&](const QStringList & lines) {
    const bool atEnd = memo->verticalScrollBar()->value() >= memo->verticalScrollBar()->maximum();
    QStringList shown;
    for (const QString & l : lines)
    {
      if (uiScripted()) fprintf(stdout, "[console] %s\n", printable(l).left(200).toUtf8().constData());
      if (l.size() <= kLineLength) shown << printable(l);
      else for (qsizetype i = 0; i < l.size(); i += kLineLength) shown << printable(l.mid(i, kLineLength));
    }
    if (shown.isEmpty()) return;
    if (uiScripted()) fflush(stdout);
    memo->appendPlainText(shown.join('\n'));
    if (atEnd) memo->verticalScrollBar()->setValue(memo->verticalScrollBar()->maximum());
  };
  auto update = [&] {
    where->setText(where->fontMetrics().elidedText(printable(outcome.directory), Qt::ElideMiddle, qMax(100, where->width()))); where->setToolTip(plainTip(printable(outcome.directory)));
    execute->setEnabled(!running() && !lost && !box->currentText().trimmed().isEmpty());
    const bool stopping = running() && current->cancel.load();
    close->setText(!running() ? T("Close") : stopping ? T("Cancelling\xE2\x80\xA6") : T("Cancel")); close->setEnabled(!stopping);
  };
  d.resized = update;
  d.cancelled = [&] { if (!running()) return false; current->cancel = true; update(); return true; };

  auto run = [&] {
    const QString text = box->currentText();
    if (running() || lost || text.trimmed().isEmpty()) return;
    remember(box, kRemoteHistory, text);
    edit->selectAll();
    if (host.ready && !host.ready()) return;
    add({ outcome.directory + "$ " + text });
    auto state = std::make_shared<Run>(); current = state;
    if (host.busy) host.busy(true);
    update();
    const std::string line = s8(text);
    QEventLoop loop;
    std::thread thread([state, line, &loop] {
      state->result = engine::consoleCommand(line, [state](const std::string & l, bool) {
        // (the window shows it as fast as it can; the server waits meanwhile)
        for (;;)
        {
          { std::lock_guard<std::mutex> lk(state->mtx); if (state->lines.size() < 5000 || state->cancel) { if (!state->cancel) state->lines << u8(l); return; } }
          std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
      }, [state] { return state->cancel.load(); });
      state->ended = true;
      QMetaObject::invokeMethod(&loop, &QEventLoop::quit, Qt::QueuedConnection);
    });
    auto take = [&] { QStringList lines; { std::lock_guard<std::mutex> lk(state->mtx); lines.swap(state->lines); } add(lines); };
    QTimer refresh; QObject::connect(&refresh, &QTimer::timeout, &d, take); refresh.start(40);
    if (!state->ended) loop.exec();
    // (the application was told to quit: every loop ends)
    while (!state->ended) { state->cancel = true; loop.processEvents(QEventLoop::AllEvents, 50); }
    refresh.stop(); thread.join(); take();
    current.reset();
    if (host.busy) host.busy(false);
    const engine::ConsoleResult & r = state->result;
    outcome.ran = true; lost = r.lost;
    if (!r.directory.empty()) outcome.directory = u8(r.directory);
    if (r.cancelled) add({ T("Cancelled. The server may go on with the command.") });
    if (lost) add({ T("The connection has been closed. Close this window to connect again.") });
    update();
    if (!r.ok && !r.cancelled && !r.error.empty() && !closeToo) appMessage(&d, T("Error"), printable(u8(r.error).replace('\n', QChar(1))).replace(QChar(0x2401), '\n'));
    if (!closeToo) edit->setFocus(); else d.done(QDialog::Rejected);
  };
  QObject::connect(execute, &QPushButton::clicked, &d, run);
  QObject::connect(close, &QPushButton::clicked, &d, &QDialog::reject);
  QObject::connect(box, &QComboBox::editTextChanged, &d, update);

  auto adjust = [&] {                       // as large as what is in it
    const QFontMetrics m = memo->fontMetrics();
    int width = 0; for (QTextBlock b = memo->document()->begin(); b.isValid(); b = b.next()) width = qMax(width, m.horizontalAdvance(b.text()));
    const QSize more(width + 30 - memo->viewport()->width(), m.lineSpacing() * (memo->blockCount() + 1) + 10 - memo->viewport()->height());
    const QRect screen = d.screen()->availableGeometry();
    d.resize((d.size() + more).expandedTo(d.minimumSize()).boundedTo(screen.size() - QSize(40, 60)));
  };
  memo->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(memo, &QWidget::customContextMenuRequested, &d, [&](const QPoint & pos) {
    QMenu m;
    m.addAction(T("&Copy"), memo, &QPlainTextEdit::copy)->setEnabled(memo->textCursor().hasSelection());
    m.addAction(T("Select &All"), memo, &QPlainTextEdit::selectAll);
    m.addSeparator(); m.addAction(T("Adjust &Window") + "\tCtrl+J", &d, adjust);
    m.exec(memo->viewport()->mapToGlobal(pos)); });
  auto * adjustKey = new QAction(&d); adjustKey->setShortcut(Qt::CTRL | Qt::Key_J); QObject::connect(adjustKey, &QAction::triggered, &d, adjust); d.addAction(adjustKey);

  if (!command.isEmpty()) { box->setEditText(command); d.show(); }
  update(); edit->setFocus();
  if (!command.isEmpty()) run();
  if (!closeToo) execDialog(d, "console");
  QSettings().setValue("console/size", d.size());
  return outcome;
}

//--- the command line ---------------------------------------------------------------
CommandLine::CommandLine(QWidget * parent) : QWidget(parent)
{
  auto * row = new QHBoxLayout(this); row->setContentsMargins(6, 2, 6, 2);
  FPrompt = new QLabel; FCombo = historyBox(kLocalHistory); FEdit = FCombo->lineEdit();
  setObjectName("commandLine"); FCombo->setObjectName("commandLineEdit");
  row->addWidget(FPrompt); row->addWidget(FCombo, 1);
  FCombo->installEventFilter(this);          // (it has the focus, not the field in it)
  setSide(false, true);
}

void CommandLine::fill()
{
  const QString text = FCombo->currentText();
  FCombo->clear(); FCombo->addItems(history::list(FRemote ? kRemoteHistory : kLocalHistory)); FCombo->setCurrentIndex(-1); FCombo->setEditText(text);
}

void CommandLine::setSide(bool remote, bool enabled)
{
  FPrompt->setText(T("Command") + (remote ? " $" : " >"));
  FCombo->setEnabled(enabled); FPrompt->setEnabled(enabled);
  if (remote == FRemote) return;
  FRemote = remote; fill();
}

void CommandLine::insert(const QStringList & names)
{
  QString text = FCombo->currentText();
  for (const QString & n : names) text += console::quoted(n) + " ";
  FCombo->setEditText(text);
}

void CommandLine::enter() { if (FCombo->isEnabled()) { FCombo->setFocus(); FEdit->selectAll(); } }

bool CommandLine::eventFilter(QObject * o, QEvent * ev)
{
  if (o == FCombo && ev->type() == QEvent::FocusIn) fill();           // (the console has the same history)
  if (o != FCombo || ev->type() != QEvent::KeyPress) return QWidget::eventFilter(o, ev);
  const auto * k = static_cast<QKeyEvent *>(ev);
  if (k->modifiers() & ~(Qt::KeypadModifier | Qt::ShiftModifier)) return QWidget::eventFilter(o, ev);
  switch (k->key())
  {
    case Qt::Key_Escape: FCombo->clearEditText(); if (onLeave) onLeave(); return true;
    case Qt::Key_Tab: case Qt::Key_Backtab: if (onLeave) onLeave(); return true;
    case Qt::Key_Return: case Qt::Key_Enter:
    {
      const QString command = FCombo->currentText();
      if (command.trimmed().isEmpty()) return true;
      // (when this key press is over: the console opens a window of its own)
      QTimer::singleShot(0, this, [this, command, remote = FRemote] {
        if (onLeave) onLeave();
        if (!onExecute || !onExecute(command, remote)) { enter(); return; }
        if (!remote && console::forHistory(command)) history::remember(kLocalHistory, command);
        FCombo->clearEditText();
      });
      return true;
    }
    default: return QWidget::eventFilter(o, ev);
  }
}
