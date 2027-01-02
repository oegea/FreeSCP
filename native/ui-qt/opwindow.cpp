//---------------------------------------------------------------------------
// opwindow.cpp - see opwindow.h
//---------------------------------------------------------------------------
#include "opwindow.h"

#include <QActionGroup>
#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>

#include "desktopstatus.h"
#include "icons.h"
#include "minimizer.h"
#include "uicommon.h"

namespace
{
// What the thread says and the window shows. The thread does not wait for the window: with small files it is much faster.
struct State
{
  std::atomic<bool> stop{false}, ended{false};
  bool background = false; int once = opwindow::Idle;       // (of the window only)
  std::mutex mtx; QString file; int finished = 0;
};
std::shared_ptr<State> current;

struct Window : QDialog
{
  std::shared_ptr<State> state;
  using QDialog::QDialog;
  // Escape and the close button are its Cancel: it goes when the work has ended
  void reject() override
  {
    if (state->stop.exchange(true)) return;
    if (auto * b = findChild<QPushButton *>("operationCancel")) { b->setEnabled(false); b->setText(T("Cancelling\xE2\x80\xA6")); }
    if (auto * b = findChild<QPushButton *>("operationBackground")) b->setEnabled(false);
  }
};
}

const char * const opwindow::kOnceNames[4] = { TN("&Stay Idle"), TN("&Disconnect Session"), TN("Slee&p Computer"), TN("&Shut Down Computer") };

bool opwindow::running() { return current != nullptr; }
void opwindow::stop() { if (current) current->stop = true; }

opwindow::Outcome opwindow::run(QWidget * parent, const QString & title, const QString & icon, int total, const std::function<void(const Step &)> & work, const Options & options)
{
  auto state = std::make_shared<State>();
  const std::shared_ptr<State> outer = current; current = state;
  bool fromDialog = false;
  if (QWidget * front = QApplication::activeModalWidget()) { parent = front; fromDialog = true; }
  Window w(parent); w.state = state; w.setWindowTitle(title); w.setMinimumWidth(440); w.setModal(true);
  auto * grid = new QGridLayout(&w); grid->setColumnStretch(2, 1); grid->setHorizontalSpacing(10); grid->setVerticalSpacing(10);
  auto * picture = new QLabel; picture->setPixmap(appIcon(icon).pixmap(32, 32)); grid->addWidget(picture, 0, 0, 2, 1, Qt::AlignTop);
  auto * file = new QLabel; file->setTextFormat(Qt::PlainText); file->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); file->setObjectName("operationFile");
  auto * bar = new QProgressBar; bar->setRange(0, total > 1 ? total : 0); bar->setFormat(total > 1 ? "%v / %m" : QString());
  // (WinSCP's order)
  auto * buttons = new QHBoxLayout; buttons->addStretch(1);
  auto button = [&](const QString & text, const char * name) { auto * b = new QPushButton(text); b->setObjectName(name); b->setAutoDefault(false); buttons->addWidget(b); return b; };
  auto * cancel = button(T("Cancel"), "operationCancel");
  // (not from a dialog: that would stay, and could be used while the work goes on)
  if (!fromDialog) QObject::connect(button(T("&Minimize"), "operationMinimize"), &QPushButton::clicked, &w, [&w] { minimizer::minimize(&w, false); });
  if (options.background)
  {
    auto * background = button(T("Proceed in &Background"), "operationBackground");
    QObject::connect(background, &QPushButton::clicked, &w, [&w, state, background] { if (!state->stop) { state->background = true; background->setEnabled(false); w.reject(); } });
  }
  if (options.onceFinished)
  {
    auto * once = button(T("Once Finished"), "operationOnce"); once->setToolTip(T("Action to perform once the operation finishes"));
    auto * menu = new QMenu(once); once->setMenu(menu);
    auto * group = new QActionGroup(menu);
    for (int i = Idle; i <= ShutDown; ++i)
    {
      QAction * a = menu->addAction(T(kOnceNames[i])); a->setCheckable(true); a->setChecked(i == Idle); a->setData(i); group->addAction(a);
      // (what has been chosen is to be seen: the button says it)
      QObject::connect(a, &QAction::triggered, once, [state, once, i] { state->once = i; once->setText(i == Idle ? T("Once Finished") : QString(T(kOnceNames[i])).remove('&')); });
    }
  }
  grid->addWidget(new QLabel(T("File:")), 0, 1); grid->addWidget(file, 0, 2); grid->addWidget(bar, 1, 1, 1, 2); grid->addLayout(buttons, 2, 0, 1, 3);
  QObject::connect(cancel, &QPushButton::clicked, &w, &QDialog::reject);
  auto show = [&] {
    QString at; int finished = 0; { std::lock_guard<std::mutex> lk(state->mtx); at = state->file; finished = state->finished; }
    const QString shown = file->fontMetrics().elidedText(at, Qt::ElideMiddle, qMax(100, file->width()));
    if (file->text() != shown) { file->setText(shown); file->setToolTip(plainTip(at)); }
    if (total > 1) { bar->setValue(qMin(finished, total)); w.setWindowTitle(QString("%1% %2").arg(100 * qMin(finished, total) / total).arg(title)); }
  };

  QElapsedTimer clock; clock.start();
  QEventLoop loop;
  std::thread thread([&] {
    // (scripted runs: as slow as a server far away, however fast this computer is)
    const int slow = uiScripted() || !qEnvironmentVariableIsEmpty("FREESCP_AT_KEYS") ? qEnvironmentVariableIntValue("FREESCP_OPERATION_MS") : 0;
    work([&, slow](const QString & at, int finished) { if (slow > 0 && !state->stop) std::this_thread::sleep_for(std::chrono::milliseconds(slow)); { std::lock_guard<std::mutex> lk(state->mtx); state->file = at; state->finished = finished; } return !state->stop.load(); });
    state->ended = true;
    QMetaObject::invokeMethod(&loop, &QEventLoop::quit, Qt::QueuedConnection);
  });
  // (what is typed in this half second is for the panel as it will be then: it is held back, not lost)
  QTimer wake; wake.start(20);
  while (!state->ended && clock.elapsed() < 500)
  {
    qApp->setProperty("inputHeld", true); loop.processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::WaitForMoreEvents); qApp->setProperty("inputHeld", false);
  }
  wake.stop();
  if (!state->ended)
  {
    QTimer refresh; QObject::connect(&refresh, &QTimer::timeout, &w, show); refresh.start(100);
    minimizer::show(&w); show();
    loop.exec();
  }
  // (the application was told to quit: every loop ends, but the work may still have a question)
  while (!state->ended) { state->stop = true; loop.processEvents(QEventLoop::AllEvents, 50); }
  thread.join();
  const bool unseen = minimizer::minimized();
  minimizer::forget(&w); w.hide();
  current = outer;
  Outcome o; o.cancelled = state->stop.load(); o.ms = clock.elapsed(); o.background = o.cancelled && state->background; o.once = o.cancelled ? Idle : state->once;
  if (unseen && !o.cancelled)            // (WinSCP's balloon)
  {
    if (uiScripted()) { fprintf(stdout, "[notification] %s\n", T("Operation was completed").toUtf8().constData()); fflush(stdout); }
    else desktopstatus::notify(T("Operation was completed"), title);
  }
  return o;
}
