// desktopstatus.cpp — see desktopstatus.h, for Linux: signals and calls on the session's D-Bus, which are lost
// harmlessly when nobody is listening.
#include "desktopstatus.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <unistd.h>
#include "uicommon.h"

namespace {

const char * const kService = "org.freedesktop.Notifications", * const kPath = "/org/freedesktop/Notifications";

// Scripted runs stay away from the session of whoever runs them: FREESCP_TEST_DBUS names a bus of their own.
// Without a bus nothing is tried: connecting would start one.
QDBusConnection & bus()
{
  static QDBusConnection c = [] {
    const QString test = qEnvironmentVariable("FREESCP_TEST_DBUS");
    if (!test.isEmpty()) return QDBusConnection::connectToBus(test, "freescp-test");
    if (uiScripted() || (qEnvironmentVariableIsEmpty("DBUS_SESSION_BUS_ADDRESS") && !QFile::exists(QString("/run/user/%1/bus").arg(::getuid()))))
      return QDBusConnection(QString());
    return QDBusConnection::sessionBus();
  }();
  return c;
}

class Listener : public QObject
{
  Q_OBJECT
public:
  std::function<void()> clicked;
  uint shown = 0;                 // the id the server gave our last notification
  bool open = false;
public slots:
  void actionInvoked(uint id, const QString &) { if (open && id == shown && clicked) clicked(); }
  void closed(uint id, uint) { if (id == shown) open = false; }
};
Listener & listener() { static Listener * l = new Listener; return *l; }

} // namespace

namespace desktopstatus {

void install(const std::function<void()> & clicked)
{
  Listener & l = listener();
  l.clicked = clicked;
  if (!bus().isConnected()) return;
  bus().connect(kService, kPath, kService, "ActionInvoked", &l, SLOT(actionInvoked(uint,QString)));
  bus().connect(kService, kPath, kService, "NotificationClosed", &l, SLOT(closed(uint,uint)));
}

// https://wiki.ubuntu.com/Unity/LauncherAPI, also understood by KDE Plasma, Dash to Dock and others
void progress(int unfinished, int percent)
{
  static int shownCount = 0, shownPercent = -1;
  if (unfinished == shownCount && (unfinished == 0 || percent == shownPercent)) return;
  shownCount = unfinished; shownPercent = percent;
  if (!bus().isConnected()) return;
  QDBusMessage m = QDBusMessage::createSignal("/org/freescp/app", "com.canonical.Unity.LauncherEntry", "Update");
  const QVariantMap p { { "count", (qlonglong)unfinished }, { "count-visible", unfinished > 0 },
                        { "progress", percent / 100.0 }, { "progress-visible", unfinished > 0 } };
  m << QString("application://FreeSCP.desktop") << p;
  bus().send(m);
}

void notify(const QString & title, const QString & text)
{
  if (!bus().isConnected()) return;
  Listener & l = listener();
  QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, kService, "Notify");
  m << QString("FreeSCP") << (l.open ? l.shown : 0u) << QString("freescp") << title << text.toHtmlEscaped()
    << QStringList{ "default", T("Open") } << QVariantMap{ { "desktop-entry", "FreeSCP" }, { "category", "transfer.complete" } } << -1;
  auto * w = new QDBusPendingCallWatcher(bus().asyncCall(m), &l);
  QObject::connect(w, &QDBusPendingCallWatcher::finished, &l, [&l, w] {
    const QDBusPendingReply<uint> r = *w;
    if (r.isValid()) { l.shown = r.value(); l.open = true; }
    w->deleteLater();
  });
}

void withdraw()
{
  Listener & l = listener();
  if (!l.open || !bus().isConnected()) return;
  l.open = false;
  QDBusMessage m = QDBusMessage::createMethodCall(kService, kPath, kService, "CloseNotification");
  m << l.shown;
  bus().send(m);
}

QImage picture(int, int) { return QImage(); }

} // namespace desktopstatus

#include "desktopstatus.moc"
