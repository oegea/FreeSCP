//---------------------------------------------------------------------------
// opwindow.cpp - see opwindow.h
//---------------------------------------------------------------------------
#include "opwindow.h"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QGridLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

#include "icons.h"
#include "uicommon.h"

namespace
{
// What the thread says and the window shows. The thread does not wait for the window: with small files it is much faster.
struct State
{
  std::atomic<bool> stop{false}, ended{false};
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
  }
};
}

bool opwindow::running() { return current != nullptr; }
void opwindow::stop() { if (current) current->stop = true; }

opwindow::Outcome opwindow::run(QWidget * parent, const QString & title, const QString & icon, int total, const std::function<void(const Step &)> & work)
{
  auto state = std::make_shared<State>();
  const std::shared_ptr<State> outer = current; current = state;
  if (QWidget * front = QApplication::activeModalWidget()) parent = front;        // (from a dialog)
  Window w(parent); w.state = state; w.setWindowTitle(title); w.setMinimumWidth(440); w.setModal(true);
  auto * grid = new QGridLayout(&w); grid->setColumnStretch(2, 1); grid->setHorizontalSpacing(10); grid->setVerticalSpacing(10);
  auto * picture = new QLabel; picture->setPixmap(appIcon(icon).pixmap(32, 32)); grid->addWidget(picture, 0, 0, 2, 1, Qt::AlignTop);
  auto * file = new QLabel; file->setTextFormat(Qt::PlainText); file->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); file->setObjectName("operationFile");
  auto * bar = new QProgressBar; bar->setRange(0, total > 1 ? total : 0); bar->setFormat(total > 1 ? "%v / %m" : QString());
  auto * buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
  auto * cancel = buttons->button(QDialogButtonBox::Cancel); cancel->setObjectName("operationCancel"); cancel->setAutoDefault(false);
  grid->addWidget(new QLabel(T("File:")), 0, 1); grid->addWidget(file, 0, 2); grid->addWidget(bar, 1, 1, 1, 2); grid->addWidget(buttons, 2, 0, 1, 3);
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
    work([&](const QString & at, int finished) { { std::lock_guard<std::mutex> lk(state->mtx); state->file = at; state->finished = finished; } return !state->stop.load(); });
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
    w.show(); show();
    loop.exec();
  }
  // (the application was told to quit: every loop ends, but the work may still have a question)
  while (!state->ended) { state->stop = true; loop.processEvents(QEventLoop::AllEvents, 50); }
  thread.join();
  w.hide();
  current = outer;
  return Outcome{ state->stop.load(), clock.elapsed() };
}
