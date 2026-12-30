//---------------------------------------------------------------------------
// keyring.cpp — see keychain.h: the Linux back end, the freedesktop Secret Service
// (https://specifications.freedesktop.org/secret-service/latest/).
//
// Why D-Bus calls and not libsecret:
//  - libsecret needs GLib. The AppImage brings the GLib of Ubuntu 22.04, which wins over the system's
//    in this process; a newer system's libsecret may need functions that one does not have.
//  - QtDBus is in every Qt here already (the X11 platform plugin needs it): no new dependency.
//  - every call can have a time limit; libsecret's blocking calls have none.
// No service, or no session bus: available() is false and nothing changes for the user.
//
// The items have libsecret's form (attributes with "xdg:schema"), so `secret-tool` and "Passwords and
// Keys" show them. The secret crosses the user's own bus in the session type "plain": whoever can
// listen there runs as the user and can ask the service for the same item.
//---------------------------------------------------------------------------
#include "keychain.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QEventLoop>
#include <QFileInfo>
#include <QMap>
#include <QTimer>
#include <algorithm>

#include "uicommon.h"

using Attributes = QMap<QString, QString>;
using Paths = QList<QDBusObjectPath>;
Q_DECLARE_METATYPE(Attributes)

// Waits for the answer to a prompt of the service (it shows its own window).
class PromptWaiter : public QObject
{
  Q_OBJECT
public:
  QEventLoop loop;
  bool completed = false, dismissed = false;
  QVariant result;
public slots:
  void onCompleted(bool d, const QDBusVariant & r) { completed = true; dismissed = d; result = r.variant(); loop.quit(); }
};

namespace {

const QString kService = "org.freedesktop.secrets";
const QString kRoot = "/org/freedesktop/secrets";
const QString kIfService = "org.freedesktop.Secret.Service";
const QString kIfCollection = "org.freedesktop.Secret.Collection";
const QString kIfItem = "org.freedesktop.Secret.Item";
const QString kIfPrompt = "org.freedesktop.Secret.Prompt";
const QString kIfSession = "org.freedesktop.Secret.Session";
const QString kSchema = "org.freescp.SavedPassword";
const int kCallMs = 5000;         // the interface waits for a call: a service that is stuck must not freeze it
const int kPromptMs = 120000;     // a person types a password in the service's window

bool gSeen = false;               // the service was there in this run
bool gMissing = false;            // ...it was looked for and was not: not again until retry()
QString gMissingWhy;
bool gMute = false;               // it did not answer in time: not asked again until retry()
bool gAsking = false;             // its window is open

const char * const kMuteText = TN("the keyring does not answer");
const char * const kLockedText = TN("the keyring is locked");

QString environment() { return qEnvironmentVariable("FREESCP_KEYCHAIN"); }

QDBusConnection bus()
{
  const QString env = environment();
  if (!env.isEmpty() && env != "default")
  {
    static const QString name = "freescp-keyring";
    static const QDBusConnection test = QDBusConnection::connectToBus(env, name);
    return test;
  }
  // Without an address libdbus would try to start a bus of its own (dbus-launch); one that nobody else
  // uses has no keyring either.
  if (qEnvironmentVariableIsEmpty("DBUS_SESSION_BUS_ADDRESS")
      && !QFileInfo::exists(qEnvironmentVariable("XDG_RUNTIME_DIR", "/nonexistent") + "/bus"))
    return QDBusConnection("freescp-no-bus");
  return QDBusConnection::sessionBus();
}

void setError(QString * error, const QString & text) { if (error) *error = text; }
bool isNone(const QDBusObjectPath & p) { return p.path().isEmpty() || p.path() == "/"; }

// One call with a time limit. False: `error` says why.
bool call(const QString & service, const QString & path, const QString & interface, const QString & method,
          const QVariantList & arguments, QVariantList & reply, QString * error)
{
  if (gMute) { setError(error, T(kMuteText)); return false; }
  if (gAsking) { setError(error, T("the keyring is waiting for an answer")); return false; }
  const QDBusConnection c = bus();
  if (!c.isConnected()) { setError(error, T("there is no session bus")); return false; }
  QDBusMessage m = QDBusMessage::createMethodCall(service, path, interface, method);
  m.setArguments(arguments);
  const QDBusMessage r = c.call(m, QDBus::Block, kCallMs);
  if (r.type() == QDBusMessage::ReplyMessage) { reply = r.arguments(); return true; }
  const QString name = r.errorName();
  if (name == "org.freedesktop.DBus.Error.NoReply" || name == "org.freedesktop.DBus.Error.Timeout"
      || name == "org.freedesktop.DBus.Error.TimedOut")
  {
    gMute = true;
    setError(error, T(kMuteText));
  }
  else if (name == "org.freedesktop.Secret.Error.IsLocked") setError(error, T(kLockedText));
  else if (name == "org.freedesktop.DBus.Error.ServiceUnknown" || name.startsWith("org.freedesktop.DBus.Error.Spawn"))
    setError(error, T("no keyring service is running"));
  else setError(error, r.errorMessage().isEmpty() ? name : r.errorMessage());
  return false;
}
bool secretCall(const QString & path, const QString & interface, const QString & method,
                const QVariantList & arguments, QVariantList & reply, QString * error)
{ return call(kService, path, interface, method, arguments, reply, error); }

bool property(const QString & path, const QString & interface, const QString & name, QVariant & value, QString * error)
{
  QVariantList r;
  if (!secretCall(path, "org.freedesktop.DBus.Properties", "Get", { interface, name }, r, error)) return false;
  value = r.value(0).value<QDBusVariant>().variant();
  return true;
}

// The keyring new items go to. Empty path and no error: the service has none.
bool defaultCollection(QDBusObjectPath & path, QString * error)
{
  QVariantList r;
  if (!secretCall(kRoot, kIfService, "ReadAlias", { QString("default") }, r, error)) return false;
  path = r.value(0).value<QDBusObjectPath>();
  if (isNone(path)) path = QDBusObjectPath();
  return true;
}

// Let the service ask the user (unlock, confirm). True: done, not refused.
bool prompt(const QDBusObjectPath & path, QVariant * result, QString * error, const QString & refused = T("access to the keyring was not allowed"))
{
  if (isNone(path)) return true;
  if (uiScripted() && qEnvironmentVariableIsEmpty("FREESCP_KEYCHAIN_PROMPT")) { setError(error, refused); return false; }
  PromptWaiter w;
  QDBusConnection c = bus();
  if (!c.connect(kService, path.path(), kIfPrompt, "Completed", &w, SLOT(onCompleted(bool, QDBusVariant))))
  { setError(error, T("the keyring cannot ask for its password")); return false; }
  // The answer to this call may come only after the user's (KeePassXC 2.6 shows its question inside of it).
  QDBusMessage m = QDBusMessage::createMethodCall(kService, path.path(), kIfPrompt, "Prompt");
  m.setArguments({ QString() });
  QDBusPendingCallWatcher called(c.asyncCall(m, kPromptMs));
  QObject::connect(&called, &QDBusPendingCallWatcher::finished, &w.loop, [&w](QDBusPendingCallWatcher * p) { if (p->isError()) w.loop.quit(); });
  QDBusServiceWatcher gone(kService, c, QDBusServiceWatcher::WatchForUnregistration);
  QObject::connect(&gone, &QDBusServiceWatcher::serviceUnregistered, &w.loop, &QEventLoop::quit);
  QTimer::singleShot(kPromptMs, &w.loop, &QEventLoop::quit);
  gAsking = true;
  // our windows are repainted meanwhile, but take no clicks: nothing else may start half-way through a save
  if (!w.completed) w.loop.exec(QEventLoop::ExcludeUserInputEvents);
  gAsking = false;
  if (!w.completed)
  {
    QVariantList ignored;
    secretCall(path.path(), kIfPrompt, "Dismiss", {}, ignored, nullptr);
    setError(error, T("the keyring's question was not answered"));
    return false;
  }
  if (w.dismissed) { setError(error, refused); return false; }
  if (result) *result = w.result;
  return true;
}

// Unlock a collection or an item, if it is locked.
bool unlock(const QDBusObjectPath & path, const QString & interface, QString * error)
{
  QVariant locked;
  if (!property(path.path(), interface, "Locked", locked, error)) return false;
  if (!locked.toBool()) return true;
  QVariantList r;
  if (!secretCall(kRoot, kIfService, "Unlock", { QVariant::fromValue(Paths{ path }) }, r, error)) return false;
  if (!prompt(r.value(1).value<QDBusObjectPath>(), nullptr, error, T(kLockedText))) return false;
  if (!property(path.path(), interface, "Locked", locked, error)) return false;
  if (locked.toBool()) { setError(error, T(kLockedText)); return false; }
  return true;
}

QVariant attributes(const keychain::Item & item)
{
  qDBusRegisterMetaType<Attributes>();
  return QVariant::fromValue(Attributes{ { "xdg:schema", kSchema }, { "service", item.service }, { "account", item.account } });
}

// The items with these attributes, in every keyring; those of `first` (the default one) come first.
bool search(const keychain::Item & item, const QDBusObjectPath & first, Paths & open, Paths & locked, QString * error)
{
  QVariantList r;
  if (!secretCall(kRoot, kIfService, "SearchItems", { attributes(item) }, r, error)) return false;
  open = qdbus_cast<Paths>(r.value(0));
  locked = qdbus_cast<Paths>(r.value(1));
  const QString prefix = first.path() + "/";
  std::stable_partition(open.begin(), open.end(), [&](const QDBusObjectPath & p) { return p.path().startsWith(prefix); });
  std::stable_partition(locked.begin(), locked.end(), [&](const QDBusObjectPath & p) { return p.path().startsWith(prefix); });
  return true;
}

// The item, unlocked. NotFound only if it really was looked for: a locked keyring may not say what is
// in it (KeePassXC), and "no password" would make a rename or a move drop it.
keychain::Result find(const keychain::Item & item, QDBusObjectPath & path, QString * error)
{
  using keychain::Result;
  QDBusObjectPath collection;
  if (!defaultCollection(collection, error)) return Result::Failed;
  Paths open, locked;
  if (!search(item, collection, open, locked, error)) return Result::Failed;
  if (open.isEmpty() && locked.isEmpty())
  {
    if (isNone(collection)) { setError(error, T("the keyring is locked, or there is none")); return Result::Failed; }
    QVariant was;
    if (!property(collection.path(), kIfCollection, "Locked", was, error)) return Result::Failed;
    if (was.toBool())
    {
      if (!unlock(collection, kIfCollection, error)) return Result::Failed;
      if (!search(item, collection, open, locked, error)) return Result::Failed;
    }
  }
  if (!open.isEmpty()) { path = open.first(); return Result::Found; }
  if (!locked.isEmpty())
  {
    path = locked.first();
    return unlock(path, kIfItem, error) ? Result::Found : Result::Failed;
  }
  // not in the open ones: another keyring that is locked may have it (NotFound, with an `error`)
  QVariant all;
  if (!property(kRoot, kIfService, "Collections", all, error)) return Result::Failed;
  for (const QDBusObjectPath & p : qdbus_cast<Paths>(all))
  {
    QVariant isLocked;
    if (!property(p.path(), kIfCollection, "Locked", isLocked, error)) return Result::Failed;
    if (isLocked.toBool()) { setError(error, T("the password is not in the default keyring, and another keyring is locked")); break; }
  }
  return Result::NotFound;
}

// A session is what secrets are handed over in; one for each operation, so that a service that was
// started again in between does not matter.
struct Session
{
  QDBusObjectPath path;
  bool open(QString * error)
  {
    QVariantList r;
    if (!secretCall(kRoot, kIfService, "OpenSession", { QString("plain"), QVariant::fromValue(QDBusVariant(QString())) }, r, error)) return false;
    path = r.value(1).value<QDBusObjectPath>();
    return true;
  }
  ~Session()
  {
    QVariantList ignored;
    if (!isNone(path)) secretCall(path.path(), kIfSession, "Close", {}, ignored, nullptr);
  }
};

bool look(QString * why)
{
  QVariantList r;
  const QString daemon = "org.freedesktop.DBus", daemonPath = "/org/freedesktop/DBus";
  if (!call(daemon, daemonPath, daemon, "NameHasOwner", { kService }, r, why)) return false;
  if (!r.value(0).toBool())
  {
    if (!call(daemon, daemonPath, daemon, "ListActivatableNames", {}, r, why)) return false;
    if (!r.value(0).toStringList().contains(kService)) { setError(why, T("no keyring service is running")); return false; }
  }
  QDBusObjectPath collection;
  if (!defaultCollection(collection, why)) return false;
  if (isNone(collection)) { setError(why, T("the keyring service has no default keyring, or it is locked")); return false; }
  return true;
}

} // namespace

namespace keychain {

bool configured()
{
  const QString env = environment();
  if (env == "off") return false;
  return !env.isEmpty() || !uiScripted();
}

bool available(QString * why)
{
  if (!configured()) { setError(why, T("no keyring is in use")); return false; }
  if (gSeen) return true;
  if (!gMissing)
  {
    if (look(&gMissingWhy)) { gSeen = true; return true; }
    gMissing = true;
  }
  setError(why, gMissingWhy);
  return false;
}

bool openNow()
{
  QDBusObjectPath collection; QVariant locked;
  return available() && defaultCollection(collection, nullptr) && !isNone(collection)
      && property(collection.path(), kIfCollection, "Locked", locked, nullptr) && !locked.toBool();
}

void retry() { gMissing = false; gMute = false; }

QString describe() { return configured() ? T("the desktop's keyring") : QString(); }

Result read(const Item & item, QByteArray & secret, QString * error)
{
  secret.clear();
  if (!configured()) { setError(error, T("no keyring is in use")); return Result::Failed; }
  QDBusObjectPath path;
  const Result found = find(item, path, error);
  if (found != Result::Found) return found;
  Session session;
  if (!session.open(error)) return Result::Failed;
  QVariantList r;
  if (!secretCall(path.path(), kIfItem, "GetSecret", { QVariant::fromValue(session.path) }, r, error)) return Result::Failed;
  if (!r.value(0).canConvert<QDBusArgument>()) { setError(error, T("the keyring gave an answer that is not a password")); return Result::Failed; }
  const QDBusArgument a = r.value(0).value<QDBusArgument>();
  if (a.currentSignature() != "(oayays)") { setError(error, T("the keyring gave an answer that is not a password")); return Result::Failed; }
  QDBusObjectPath in; QByteArray parameters; QString type;
  a.beginStructure(); a >> in >> parameters >> secret >> type; a.endStructure();
  return Result::Found;
}

bool write(const Item & item, const QByteArray & secret, QString * error)
{
  if (!configured()) { setError(error, T("no keyring is in use")); return false; }
  QDBusObjectPath collection;
  if (!defaultCollection(collection, error)) return false;
  if (isNone(collection)) { setError(error, T("the keyring service has no default keyring, or it is locked")); return false; }
  if (!unlock(collection, kIfCollection, error)) return false;
  Session session;
  if (!session.open(error)) return false;
  QVariantMap properties;
  properties[kIfItem + ".Label"] = item.label;
  properties[kIfItem + ".Attributes"] = attributes(item);
  QDBusArgument value;
  value.beginStructure(); value << session.path << QByteArray() << secret << QString("text/plain"); value.endStructure();
  QVariantList r;
  if (!secretCall(collection.path(), kIfCollection, "CreateItem", { properties, QVariant::fromValue(value), true }, r, error)) return false;
  QDBusObjectPath created = r.value(0).value<QDBusObjectPath>();
  if (isNone(created))
  {
    QVariant result;
    if (!prompt(r.value(1).value<QDBusObjectPath>(), &result, error)) return false;
    created = result.value<QDBusObjectPath>();
    if (isNone(created)) { setError(error, T("the keyring did not store the password")); return false; }
  }
  // An older one in another keyring (the default one was changed) would come back when this one is gone.
  Paths open, locked;
  if (search(item, collection, open, locked, nullptr) && open.contains(created))
    for (const QDBusObjectPath & p : open)
      if (p != created) secretCall(p.path(), kIfItem, "Delete", {}, r, nullptr);
  return true;
}

bool remove(const Item & item, QString * error)
{
  if (!configured()) return true;
  for (int i = 0; i < 10; ++i)            // also those in other keyrings
  {
    QDBusObjectPath path;
    const Result found = find(item, path, error);
    if (found == Result::NotFound) return true;
    if (found == Result::Failed) return false;
    QVariantList r;
    if (!secretCall(path.path(), kIfItem, "Delete", {}, r, error)) return false;
    if (!prompt(r.value(0).value<QDBusObjectPath>(), nullptr, error)) return false;
  }
  setError(error, T("the keyring did not delete the password"));
  return false;
}

} // namespace keychain

#include "keyring.moc"
