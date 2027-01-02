//---------------------------------------------------------------------------
// minimizer.cpp - see minimizer.h
//---------------------------------------------------------------------------
#include "minimizer.h"

#include <QApplication>
#include <QDialog>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QEventLoopLocker>
#include <QList>
#include <QPointer>
#include <QSystemTrayIcon>
#include <QTimer>

#include <memory>

#include "uicommon.h"
#include "uioptions.h"

namespace
{
struct Minimizer : QObject
{
  QPointer<QWidget> window;
  QList<QPointer<QWidget>> hidden;              // dialogs that come back with the window
  std::unique_ptr<QSystemTrayIcon> icon;
  std::unique_ptr<QEventLoopLocker> running;    // (Qt ends an application when its last window is closed: here that may be a message while all is hidden)
  bool inTray = false, down = false;
  QElapsedTimer since;

  void say(const char * what) const { if (uiScripted()) { fprintf(stdout, "[minimizer] %s\n", what); fflush(stdout); } }
  void toTray()
  {
    if (inTray || !window || !minimizer::trayPossible()) return;
    if (!icon)
    {
      icon.reset(new QSystemTrayIcon(window->windowIcon().isNull() ? QApplication::windowIcon() : window->windowIcon()));
      QObject::connect(icon.get(), &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason) { minimizer::restore(); });
    }
    icon->setToolTip(window->windowTitle()); icon->show();
    running.reset(new QEventLoopLocker); inTray = true;
    window->hide(); say("tray");
  }
  void back()          // the window is there again: what was hidden with it, too
  {
    if (!down) return;
    down = false; say("restored");
    dialogs();
  }
  // Not while a question is open: shown after it, a modal dialog would be in front of it, and neither could be answered
  void dialogs()
  {
    if (down) return;
    if (QWidget * m = QApplication::activeModalWidget(); m != nullptr) { if (!hidden.isEmpty()) QTimer::singleShot(50, this, [this] { dialogs(); }); return; }
    const QList<QPointer<QWidget>> all = hidden; hidden.clear();
    for (const QPointer<QWidget> & d : all) if (d) { d->show(); d->raise(); d->activateWindow(); }
  }
  bool eventFilter(QObject * o, QEvent * e) override
  {
    if (o == window && e->type() == QEvent::WindowStateChange)
    {
      if (window->isMinimized()) { if (!down) { down = true; since.start(); say("minimized"); } if (gUi.minimizeToTray) QTimer::singleShot(0, this, [this] { if (window && window->isMinimized()) toTray(); }); }
      else if (!inTray) QTimer::singleShot(0, this, [this] { if (window && !window->isMinimized()) back(); });
    }
    else if (o == window && e->type() == QEvent::WindowTitleChange && inTray) icon->setToolTip(window->windowTitle());
    // Quit: Qt asks the windows that are visible whether they may be closed. Hidden, it would not ask, and the transfers would just end.
    else if (o == qApp && e->type() == QEvent::Quit && inTray) minimizer::restore();
    // A question, or an error: it is for the user, who would not know what it is about without the window
    else if (down && e->type() == QEvent::Show && o != window)
      if (auto * d = qobject_cast<QDialog *>(o); d != nullptr && d->isWindow() && d->isModal() && !hidden.contains(QPointer<QWidget>(d)))
        QTimer::singleShot(0, d, [d] { minimizer::restore(); d->raise(); d->activateWindow(); });
    return false;
  }
};
Minimizer * it = nullptr;
}

void minimizer::install(QWidget * window)
{
  if (it != nullptr) return;
  it = new Minimizer; it->window = window; it->setParent(window);
  qApp->installEventFilter(it);
  // A click on the Dock icon, when there is no window to be shown. (Minimizing itself changes the state of the application, too.)
  QObject::connect(qApp, &QGuiApplication::applicationStateChanged, it, [](Qt::ApplicationState s) { if (s == Qt::ApplicationActive && it->inTray && it->since.elapsed() > 1000) minimizer::restore(); });
}

bool minimizer::trayPossible()
{
  if (uiScripted() || !qEnvironmentVariableIsEmpty("FREESCP_AT_KEYS")) return !qEnvironmentVariableIsEmpty("FREESCP_TEST_TRAY");        // (no icon in the developer's menu bar; off screen there is none)
  return QSystemTrayIcon::isSystemTrayAvailable();
}

void minimizer::minimize(QWidget * dialog, bool toTray)
{
  if (it == nullptr || !it->window) return;
  if (!it->down) { it->down = true; it->since.start(); it->say("minimized"); }
  if (dialog != nullptr) { it->hidden << dialog; dialog->hide(); }
  it->window->showMinimized();
  if (toTray || gUi.minimizeToTray) it->toTray();
}

void minimizer::forget(QWidget * dialog) { if (it != nullptr) it->hidden.removeAll(QPointer<QWidget>(dialog)); }
bool minimizer::minimized() { return it != nullptr && it->down; }

void minimizer::show(QWidget * dialog)
{
  if (minimized()) it->hidden << dialog; else dialog->show();
}

void minimizer::restore()
{
  if (it == nullptr || !it->window || !it->down) return;
  const bool tray = it->inTray; it->inTray = false;
  it->window->setWindowState(it->window->windowState() & ~Qt::WindowMinimized);
  it->window->show(); it->window->raise(); it->window->activateWindow();
  if (tray) { it->icon->hide(); it->running.reset(); }       // (not before there is a window)
  it->back();
}

void minimizer::run(QDialog & dialog)
{
  dialog.setWindowModality(Qt::ApplicationModal);
  QEventLoop loop; QObject::connect(&dialog, &QDialog::finished, &loop, &QEventLoop::quit);
  dialog.show(); loop.exec();
  forget(&dialog);
}
