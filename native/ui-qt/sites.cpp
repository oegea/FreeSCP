//---------------------------------------------------------------------------
// sites.cpp — see sites.h.
//---------------------------------------------------------------------------
#include "nameorder.h"
#include "sites.h"
#include "secrets.h"
#include "sitelogic.h"
#include "uicommon.h"

#include <QApplication>
#include <QMap>
#include <QSet>
#include <algorithm>
#include <QSettings>
#include <QTemporaryDir>
#include <QVariant>

namespace {

// Protocol <-> what saved sites store as "protocol" (also the index in the Login dialog's list).
const engine::Protocol kProtocols[] = { engine::Protocol::Sftp, engine::Protocol::Scp, engine::Protocol::Ftp,
                                        engine::Protocol::WebDav, engine::Protocol::S3, engine::Protocol::Rclone };
int protocolIndex(engine::Protocol p)
{
  for (int i = 0; i < 6; ++i) if (kProtocols[i] == p) return i;
  return 0;
}

QString siteKey(const QString & name) { return u8(sitelogic::key(s8(name))); }
void sortNames(QStringList & names) { nameorder::sort(names, true); }      // "Site 2" before "Site 10"

} // namespace

//--- saved sites -------------------------------------------------------------
QStringList savedSiteNames()
{
  QSettings s;
  s.beginGroup("sites");
  QStringList names;
  for (const QString & k : s.childGroups()) names << u8(sitelogic::nameOf(s8(k)));
  s.endGroup();
  sortNames(names);
  return names;
}

namespace {
// engine::SiteOptions <-> the settings
struct OptionReader
{
  QSettings & s;
  void operator()(const char * key, bool & v) const { v = s.value(key, v).toBool(); }
  void operator()(const char * key, std::string & v) const { v = s8(s.value(key, u8(v)).toString()); }
  void operator()(const char * key, int & v, int min, int max) const { v = qBound(min, s.value(key, v).toInt(), max); }
};
struct OptionValues
{
  QMap<QString, QVariant> & m;
  void operator()(const char * key, const bool & v) const { m[key] = v; }
  void operator()(const char * key, const std::string & v) const { m[key] = u8(v); }
  void operator()(const char * key, const int & v, int, int) const { m[key] = v; }
};
// Everything of a site but its passwords, in the group `s` is in.
void readFields(QSettings & s, engine::ConnectOptions & o)
{
  o.protocol = kProtocols[qBound(0, s.value("protocol", 0).toInt(), 5)];
  o.host = s8(s.value("host").toString());
  o.port = s.value("port", 22).toInt();
  o.user = s8(s.value("user").toString());
  o.keyFile = s8(s.value("keyFile").toString());
  o.useAgent = s.value("useAgent", true).toBool();
  o.agentForward = s.value("agentForward", false).toBool();
  // Sites saved before 0.3 have no "tls" key (the Encryption choice was not stored): an HTTP-based
  // site on port 443 was necessarily meant as HTTPS.
  o.tls = s.contains("tls") ? s.value("tls").toBool()
                            : ((o.protocol == engine::Protocol::WebDav || o.protocol == engine::Protocol::S3) && o.port == 443);
  o.ftpExplicitTls = s.value("ftpExplicitTls", true).toBool();
  o.ftpPassive = s.value("ftpPassive", true).toBool();
  o.serverCrLf = s.value("serverCrLf", false).toBool();
  o.utf8Names = qBound(0, s.value("utf8Names", 0).toInt(), 2);
  o.proxyMethod = s.value("proxyMethod", 0).toInt();
  if (!engine::isFtpProxy(o.proxyMethod)) o.proxyMethod = qBound(0, o.proxyMethod, 5);
  o.proxyHost = s8(s.value("proxyHost").toString());
  o.proxyPort = s.value("proxyPort", 0).toInt();
  o.proxyUser = s8(s.value("proxyUser").toString());
  o.tunnel = s.value("tunnel", false).toBool();
  o.tunnelHost = s8(s.value("tunnelHost").toString());
  o.tunnelPort = s.value("tunnelPort", 22).toInt();
  o.tunnelUser = s8(s.value("tunnelUser").toString());
  o.tunnelKeyFile = s8(s.value("tunnelKeyFile").toString());
  o.remoteDir = s8(s.value("remoteDir").toString());
  o.localDir = s8(s.value("localDir").toString());
  o.timeout = qBound(5, s.value("timeout", 15).toInt(), 6000);
  o.pingType = qBound(0, s.value("pingType", 0).toInt(), 2);
  o.pingInterval = qBound(1, s.value("pingInterval", 30).toInt(), 3600);
  o.ftpPingType = qBound(0, s.value("ftpPingType", 1).toInt(), 2);
  o.ftpPingInterval = qBound(1, s.value("ftpPingInterval", 30).toInt(), 3600);
  o.color = s.value("color", 0).toInt() & 0xFFFFFF;
  o.note = s8(s.value("note").toString());
  engine::eachSiteOption(o, OptionReader{ s });
}
// The passwords; `owner`: see secrets.h
void readSecrets(QSettings & s, const QString & owner, engine::ConnectOptions & o)
{
  QWidget * top = QApplication::activeWindow();
  const struct { const char * key; std::string & value; } all[] = { { "pass", o.password }, { "proxyPass", o.proxyPassword }, { "tunnelPass", o.tunnelPassword }, { "s3Token", o.s3Token },
    { "ftpAccount", o.ftpAccount }, { "certPass", o.certPass }, { "encryptKey", o.encryptKey } };
  for (const auto & f : all) f.value = s8(secrets::fromStored(owner, f.key, s.value(f.key).toString(), top, nullptr));
}
} // namespace

QMap<QString, QVariant> changedSiteOptions(const engine::ConnectOptions & o)
{
  QMap<QString, QVariant> all, defaults, changed;
  engine::eachSiteOption(o, OptionValues{ all });
  const engine::ConnectOptions untouched;
  engine::eachSiteOption(untouched, OptionValues{ defaults });
  for (auto i = all.constBegin(); i != all.constEnd(); ++i) if (i.value() != defaults.value(i.key())) changed[i.key()] = i.value();
  return changed;
}

bool loadSite(const QString & name, engine::ConnectOptions & o, bool passwords)
{
  const QString key = siteKey(name);
  QSettings s;
  if (!s.childGroups().contains("sites")) return false;
  s.beginGroup("sites/" + key);
  if (s.childKeys().isEmpty()) { s.endGroup(); return false; }
  o = engine::ConnectOptions();
  o.siteName = s8(name);
  readFields(s, o);
  if (!passwords) { s.endGroup(); return true; }
  // encrypted values need the master password: asked for once per run; without it the password is
  // simply not filled in (the connection then asks for it, as for a site saved without one)
  readSecrets(s, key, o);
  s.endGroup();
  return true;
}

namespace {
void writeFields(QSettings & s, const engine::ConnectOptions & o)
{
  s.setValue("protocol", protocolIndex(o.protocol));
  s.setValue("host", u8(o.host));
  s.setValue("port", o.port);
  s.setValue("user", u8(o.user));
  s.setValue("keyFile", u8(o.keyFile));
  s.setValue("useAgent", o.useAgent);
  s.setValue("agentForward", o.agentForward);
  s.setValue("tls", o.tls);
  s.setValue("ftpExplicitTls", o.ftpExplicitTls);
  s.setValue("ftpPassive", o.ftpPassive);
  s.setValue("serverCrLf", o.serverCrLf);
  s.setValue("utf8Names", o.utf8Names);
  s.setValue("proxyMethod", o.proxyMethod);
  s.setValue("proxyHost", u8(o.proxyHost));
  s.setValue("proxyPort", o.proxyPort);
  s.setValue("proxyUser", u8(o.proxyUser));
  s.setValue("tunnel", o.tunnel);
  s.setValue("tunnelHost", u8(o.tunnelHost));
  s.setValue("tunnelPort", o.tunnelPort);
  s.setValue("tunnelUser", u8(o.tunnelUser));
  s.setValue("tunnelKeyFile", u8(o.tunnelKeyFile));
  if (!o.remoteDir.empty()) s.setValue("remoteDir", u8(o.remoteDir));
  if (!o.localDir.empty()) s.setValue("localDir", u8(o.localDir));
  // only what differs from WinSCP's defaults
  const engine::ConnectOptions defaults;
  if (o.timeout != defaults.timeout) s.setValue("timeout", o.timeout);
  if (o.pingType != defaults.pingType) s.setValue("pingType", o.pingType);
  if (o.pingInterval != defaults.pingInterval) s.setValue("pingInterval", o.pingInterval);
  if (o.ftpPingType != defaults.ftpPingType) s.setValue("ftpPingType", o.ftpPingType);
  if (o.ftpPingInterval != defaults.ftpPingInterval) s.setValue("ftpPingInterval", o.ftpPingInterval);
  if (o.color != 0) s.setValue("color", o.color);
  if (!o.note.empty()) s.setValue("note", u8(o.note));
  const QMap<QString, QVariant> options = changedSiteOptions(o);
  for (auto i = options.constBegin(); i != options.constEnd(); ++i) s.setValue(i.key(), i.value());
}
bool g_notWritten = false;           // why the last saveSite failed
} // namespace

SiteUpdate updateSite(const QString & name, const engine::ConnectOptions & before, const engine::ConnectOptions & after)
{
  // as they would be stored
  QTemporaryDir dir; if (!dir.isValid()) return SiteUpdate::Failed;
  auto fields = [&](const char * file, const engine::ConnectOptions & o) {
    QSettings f(dir.filePath(file), QSettings::IniFormat); writeFields(f, o);
    QMap<QString, QVariant> m; for (const QString & k : f.allKeys()) m[k] = f.value(k); return m; };
  const QMap<QString, QVariant> from = fields("a.ini", before), to = fields("b.ini", after);
  if (from == to) return SiteUpdate::Same;
  QSettings s; s.beginGroup("sites/" + siteKey(name));
  const auto key = [](const engine::ConnectOptions & o) { return (o.protocol == engine::Protocol::Sftp || o.protocol == engine::Protocol::Scp) && !o.keyFile.empty(); };
  if ((key(before) != key(after) && !s.value("pass").toString().isEmpty()) || (before.tunnelKeyFile.empty() != after.tunnelKeyFile.empty() && !s.value("tunnelPass").toString().isEmpty()))
    return SiteUpdate::WouldMix;
  // (a site saved before 0.3: readFields takes it from the port, which may be what is changed)
  if (!s.contains("tls")) s.setValue("tls", after.tls);
  for (auto i = from.constBegin(); i != from.constEnd(); ++i) if (!to.contains(i.key())) s.remove(i.key());
  for (auto i = to.constBegin(); i != to.constEnd(); ++i) if (from.value(i.key()) != i.value()) s.setValue(i.key(), i.value());
  s.endGroup(); s.sync();
  return s.status() == QSettings::NoError ? SiteUpdate::Changed : SiteUpdate::Failed;
}

QString siteNotSaved()
{
  return g_notWritten ? T("The site was not saved: the settings of FreeSCP cannot be written. The disk may be full.")
                      : T("The site was not saved: its password could not be stored (master password / keychain).");
}

bool saveSite(const QString & name, const engine::ConnectOptions & o, const QString & carryFrom, bool ask)
{
  g_notWritten = false;
  if (ask) secrets::askAgain();      // saving is something the user asked for: the prompt may come back
  // With a master password the passwords are stored encrypted, with the keychain in its items -
  // never as plain text because the master password was not given or the keychain refused: then
  // the site is not saved at all.
  QWidget * top = QApplication::activeWindow();
  QSettings s;
  const QString to = siteKey(name), from = carryFrom.isEmpty() ? to : siteKey(carryFrom);
  auto who = [](const std::string & user, const std::string & host) {
    return host.empty() ? u8(user) : user.empty() ? u8(host) : u8(user) + "@" + u8(host);
  };
  QList<secrets::Undo> undo;
  // Whose the stored secret is: another server saved over a site must not inherit its password, which the next login would send there.
  auto was = [&](const char * k) { return s.value("sites/" + from + "/" + k); };
  const bool sameServer = was("host").toString().compare(u8(o.host), Qt::CaseInsensitive) == 0 && was("port").toInt() == o.port && was("user").toString() == u8(o.user) && was("protocol").toInt() == protocolIndex(o.protocol),
    // (a proxy or tunnel that was taken out: there is nobody it could be sent to)
    sameProxy = o.proxyHost.empty() || (was("proxyHost").toString().compare(u8(o.proxyHost), Qt::CaseInsensitive) == 0 && was("proxyPort").toInt() == o.proxyPort && was("proxyUser").toString() == u8(o.proxyUser)),
    sameTunnel = o.tunnelHost.empty() || (was("tunnelHost").toString().compare(u8(o.tunnelHost), Qt::CaseInsensitive) == 0 && was("tunnelPort").toInt() == o.tunnelPort && was("tunnelUser").toString() == u8(o.tunnelUser));
  bool dropped = false;
  auto store = [&](const char * key, const std::string & plain, const QString & whoText, QString & value, bool same) {
    // Not unlocked (master password not given / keychain refused): the form was filled without the
    // protected passwords. An empty one means "could not be read", and saving must not wipe it.
    const QString stored = s.value("sites/" + from + "/" + key).toString();
    // Neither must one value that cannot be read although the others can (damaged, or the keychain refuses that item). Only the
    // encryption key is known to be there: a site that encrypts has one. And it cannot be typed again, as a password can.
    const bool lostKey = plain.empty() && o.encryptFiles && qstrcmp(key, "encryptKey") == 0;
    const bool unread = (lostKey || !secrets::unlocked()) && plain.empty() && secrets::isProtected(stored);
    if (unread && !same) dropped = true;
    if (unread && same)
    {
      if (secrets::isInKeychain(stored) && (from != to)) return false;   // cannot move an item it cannot read
      value = stored;
      return true;
    }
    bool ok = true;
    value = secrets::toStored(to, key, u8(plain), whoText, top, &ok, &undo);
    return ok;
  };
  QString pass, proxyPass, tunnelPass, s3Token, encryptKey, ftpAccount, certPass;
  if (!store("pass", o.password, who(o.user, o.host), pass, sameServer)
      || !store("proxyPass", o.proxyPassword, who(o.proxyUser, o.proxyHost), proxyPass, sameProxy)
      || !store("tunnelPass", o.tunnelPassword, who(o.tunnelUser, o.tunnelHost), tunnelPass, sameTunnel)
      || !store("s3Token", o.s3Token, who(o.user, o.host), s3Token, sameServer)
      || !store("ftpAccount", o.ftpAccount, who(o.user, o.host), ftpAccount, sameServer)
      || !store("certPass", o.tlsCert.empty() ? std::string() : o.certPass, u8(o.tlsCert).section('/', -1), certPass, o.tlsCert.empty() || was("tlsCert").toString() == u8(o.tlsCert))      // (of that file, whatever the server is)
      || !store("encryptKey", o.encryptFiles ? o.encryptKey : std::string(), who(o.user, o.host), encryptKey, true))          // (never sent to anybody, and cannot be typed again)
  {
    secrets::undoStored(undo);               // not saved means none of it, also in the keychain
    return false;
  }
  QMap<QString, QVariant> before;            // see below
  s.beginGroup("sites/" + to); for (const QString & k : s.allKeys()) before[k] = s.value(k); s.endGroup();
  s.remove("sites/" + to);                   // no stale keys from an earlier version of the site
  s.beginGroup("sites/" + to);
  writeFields(s, o);
  s.setValue("pass", pass);                  // as typed, encrypted, or "keychain:" (secrets.h)
  s.setValue("proxyPass", proxyPass);
  s.setValue("tunnelPass", tunnelPass);
  if (!s3Token.isEmpty()) s.setValue("s3Token", s3Token);
  if (!ftpAccount.isEmpty()) s.setValue("ftpAccount", ftpAccount);
  if (!certPass.isEmpty()) s.setValue("certPass", certPass);
  if (!encryptKey.isEmpty()) s.setValue("encryptKey", encryptKey);
  s.endGroup();
  s.sync();                                  // persist immediately (survives an abrupt close)
  if (s.status() == QSettings::AccessError)  // the disk is full, or the file must not be written: "saved" would be wrong, and Rename would delete the old one
  {
    // What was set stays in memory, is read by the next QSettings and written with whatever is stored next: the new host would come together
    // with the old password, which is back in the keychain.
    s.remove("sites/" + to);
    s.beginGroup("sites/" + to); for (auto i = before.constBegin(); i != before.constEnd(); ++i) s.setValue(i.key(), i.value()); s.endGroup();
    secrets::undoStored(undo);
    g_notWritten = true;
    return false;
  }
  if (dropped)
    appWarning(top, T("Save session"), T("The site \"%1\" was saved without the password that was stored under this name: it belongs to another server or user. You are asked for the password when you connect.", name));
  return true;
}

bool renameSite(const QString & from, const QString & to)
{
  engine::ConnectOptions o;
  if (!loadSite(from, o)) return false;
  if (!saveSite(to, o, from)) return false;
  if (from != to) deleteSite(from);
  // workspaces refer to it by its name
  QSettings s;
  for (const QString & w : workspaceNames())
  {
    s.beginGroup("workspaces/" + w);
    for (const QString & i : s.childGroups()) if (s.value(i + "/link").toString() == siteKey(from)) s.setValue(i + "/link", siteKey(to));
    s.endGroup();
  }
  return true;
}

void deleteSite(const QString & name)
{
  secrets::forgetSite(siteKey(name), QApplication::activeWindow());                 // its keychain items
  QSettings s;
  s.remove("sites/" + siteKey(name));
  s.sync();
}

void rememberSiteDirectories(const QString & name, const QString & remote, const QString & local, bool syncBrowsing)
{
  QSettings s;
  if (name.isEmpty() || !savedSiteNames().contains(name)) return;
  s.beginGroup("sites/" + siteKey(name));
  if (!s.value("rememberDir", false).toBool()) return;
  if (!remote.isEmpty()) s.setValue("remoteDir", remote);
  if (!local.isEmpty()) s.setValue("localDir", local);
  if (syncBrowsing) s.setValue("syncBrowsing", true); else s.remove("syncBrowsing");
  s.endGroup();
  s.sync();
}

void confirmSiteCommands(const QString & name, const engine::ConnectOptions & o)
{
  if (!savedSiteNames().contains(name)) return;
  QSettings s;
  s.beginGroup("sites/" + siteKey(name));
  engine::ConnectOptions stored;
  readFields(s, stored);
  if (engine::siteCommands(stored) == engine::siteCommands(o)) s.remove("commandsUnseen");
  s.endGroup();
  s.sync();
}

PasswordUpdate updateSitePassword(const engine::ConnectOptions & o, const std::string & password)
{
  const QString name = u8(o.siteName);
  if (name.isEmpty() || !savedSiteNames().contains(name) || !o.keyFile.empty()) return PasswordUpdate::NotStored;
  const QString key = siteKey(name);
  QSettings s;
  s.beginGroup("sites/" + key);
  engine::ConnectOptions stored; readFields(s, stored);
  const bool has = !s.value("pass").toString().isEmpty();
  s.endGroup();
  // (the tab may have been opened with another user or host than the site has by now; no password stored: the user's choice)
  if (!has || stored.host != o.host || stored.port != o.port || stored.user != o.user || !stored.keyFile.empty()) return PasswordUpdate::NotStored;
  secrets::askAgain();
  bool ok = true;
  const QString value = secrets::toStored(key, "pass", u8(password), u8(o.user) + "@" + u8(o.host), QApplication::activeWindow(), &ok);
  if (!ok) return PasswordUpdate::Failed;
  s.setValue("sites/" + key + "/pass", value);
  s.sync();
  return s.status() == QSettings::NoError ? PasswordUpdate::Stored : PasswordUpdate::Failed;
}

int siteColor(const QString & name) { return QSettings().value("sites/" + siteKey(name) + "/color", 0).toInt() & 0xFFFFFF; }
bool siteEncrypts(const QString & name) { return !QSettings().value("sites/" + siteKey(name) + "/encryptKey").toString().isEmpty(); }
QString siteSearchText(const QString & name)
{ QSettings s; s.beginGroup("sites/" + siteKey(name)); return s.value("host").toString() + "\n" + s.value("user").toString() + "\n" + s.value("note").toString(); }
QString siteFolder(const QString & name) { return u8(sitelogic::folderOf(s8(name))); }
QString siteBaseName(const QString & name) { return u8(sitelogic::baseName(s8(name))); }
QString cleanSiteName(const QString & name) { return u8(sitelogic::clean(s8(name))); }

QStringList siteFolders()
{
  QStringList r;
  for (const QString & n : savedSiteNames())
    for (QString f = siteFolder(n); !f.isEmpty(); f = siteFolder(f)) if (!r.contains(f)) r << f;
  sortNames(r);
  return r;
}

QStringList sitesIn(const QString & folder)
{
  QStringList r;
  for (const QString & n : savedSiteNames()) if (sitelogic::isIn(s8(n), s8(folder))) r << n;
  return r;
}

bool moveSiteFolder(const QString & from, const QString & to, QString * error)
{
  const QStringList all = savedSiteNames(), sites = sitesIn(from);
  QList<QPair<QString, QString>> moves;
  for (const QString & n : sites)
  {
    const QString t = u8(sitelogic::moved(s8(n), s8(from), s8(to)));
    if (t == n) continue;
    if (all.contains(t) && !sites.contains(t)) { if (error) *error = T("A site named \"%1\" already exists.", t); return false; }
    moves.append({ n, t });
  }
  for (const auto & m : moves)
    if (!renameSite(m.first, m.second))
    {
      if (error) *error = T("The site \"%1\" was not moved: its password could not be read or stored (master password / keychain).", m.first);
      return false;
    }
  return true;
}

//--- workspaces ----------------------------------------------------------------
// "workspaces/<name>/<0000>/...": link = the saved site's key, or the fields of a site of its own
// (WinSCP: TStoredSessionList::SaveWorkspaceData).
QStringList workspaceNames()
{
  QSettings s;
  s.beginGroup("workspaces");
  QStringList names = s.childGroups();
  s.endGroup();
  sortNames(names);
  return names;
}

static const char * const kSecretKeys[] = { "pass", "proxyPass", "tunnelPass", "s3Token", "ftpAccount", "certPass", "encryptKey" };
static QStringList workspaceOwners(const QString & name)
{
  QSettings s; QStringList r;
  s.beginGroup("workspaces/" + name);
  for (const QString & i : s.childGroups()) r << "workspaces/" + name + "/" + i;
  return r;
}
bool workspaceHasPasswords(const QString & name)
{
  const QSettings s;
  for (const QString & o : workspaceOwners(name)) for (const char * k : kSecretKeys) if (!s.value(o + "/" + k).toString().isEmpty()) return true;
  return false;
}
// The new one is complete before anything of the old one goes: a password may have to be asked for, and the program may end meanwhile.
void saveWorkspace(const QString & name, const QList<WorkspaceTab> & tabs, bool passwords)
{
  QSettings s;
  QWidget * top = QApplication::activeWindow();
  const auto whose = [](const QString & protocol, const QString & user, const QString & host, const QString & port) { return protocol + " " + user + "@" + host + ":" + port; };
  // What is stored and cannot be read now (no master password given, the keychain refused): the tabs came without it, and must not lose it
  struct Old { QString owner, whose; QMap<QString, QString> stored; };
  QList<Old> old;
  const bool readable = secrets::unlocked();
  for (const QString & o : workspaceOwners(name))
  {
    Old x; x.owner = o; x.whose = whose(s.value(o + "/protocol").toString(), s.value(o + "/user").toString(), s.value(o + "/host").toString(), s.value(o + "/port").toString());
    for (const char * k : kSecretKeys) if (const QString v = s.value(o + "/" + k).toString(); !v.isEmpty()) x.stored[k] = v;
    old << x;
  }
  const QStringList sites = savedSiteNames();
  struct New { QString owner; bool own = false; QMap<QString, QString> stored; };
  QList<New> made; QSet<QString> taken;
  // A tab whose password stays in the keychain as it is keeps its number, which names the item there
  for (const WorkspaceTab & t : tabs)
  {
    New n; const QString site = u8(t.o.siteName);
    n.own = !t.local && (site.isEmpty() || !sites.contains(site));
    if (n.own && passwords)            // (what the tab has is written over it below; what it has not, could not be read: also an item that is not in the keychain of today)
      for (const Old & x : old)
        if (!taken.contains(x.owner) && !x.stored.isEmpty() && x.whose == whose(QString::number(protocolIndex(t.o.protocol)), u8(t.o.user), u8(t.o.host), QString::number(t.o.port)))
        { n.owner = x.owner; for (auto i = x.stored.constBegin(); i != x.stored.constEnd(); ++i) if (secrets::isProtected(i.value())) n.stored[i.key()] = i.value(); taken << x.owner; break; }
    made << n;
  }
  // The places in front of and behind those that are kept: the order of the tabs is that of the numbers. If it cannot be kept, encrypted values move, and
  // items of the keychain that refuses are left where they are, without a tab.
  bool inOrder = true; int last = -1;
  const auto number = [](const QString & owner) { return owner.section('/', -1).toInt(nullptr, 16); };
  for (int i = 0; i < made.size(); ++i)
  {
    if (!made[i].owner.isEmpty() && number(made[i].owner) > last + 0 && number(made[i].owner) >= i) { last = number(made[i].owner); continue; }
    if (!made[i].owner.isEmpty()) inOrder = false;
    ++last;
  }
  int next = 0;
  for (New & n : made)
  {
    if (inOrder && !n.owner.isEmpty()) { next = number(n.owner) + 1; continue; }
    const QString owner = QString("workspaces/%1/%2").arg(name).arg(next++, 4, 16, QChar('0'));
    if (!n.owner.isEmpty() && owner != n.owner) for (const char * k : kSecretKeys) if (secrets::isInKeychain(n.stored.value(k))) n.stored.remove(k);
    n.owner = owner;
  }
  // (with a master password that was not given nothing new can be stored, and a window that is closing does not ask for it)
  const bool canStore = !secrets::masterEnabled() || readable;
  for (int t = 0; passwords && canStore && t < tabs.size(); ++t)
  {
    const engine::ConnectOptions & o = tabs[t].o; New & n = made[t];
    if (!n.own) continue;
    const std::string * const values[] = { &o.password, &o.proxyPassword, &o.tunnelPassword, &o.s3Token, &o.ftpAccount, &o.certPass, &o.encryptKey };
    const QString who = o.host.empty() ? u8(o.user) : u8(o.user) + "@" + u8(o.host);
    bool ok = true;
    for (int i = 0; i < 7 && ok; ++i)
      if (!values[i]->empty()) { const QString v = secrets::toStored(n.owner, kSecretKeys[i], u8(*values[i]), who, top, &ok); if (ok) n.stored[kSecretKeys[i]] = v; }
  }
  // Now: items of the keychain that nobody uses any more, and the settings
  QMap<QString, QMap<QString, QString>> kept; for (const New & n : made) kept[n.owner] = n.stored;
  for (const Old & x : old)
    for (auto i = x.stored.constBegin(); i != x.stored.constEnd(); ++i)
      if (secrets::isInKeychain(i.value()) && !secrets::isInKeychain(kept.value(x.owner).value(i.key()))) secrets::forgetItem(x.owner, i.key(), top);
  s.remove("workspaces/" + name);
  for (int i = 0; i < tabs.size(); ++i)
  {
    const WorkspaceTab & t = tabs[i]; const New & n = made[i];
    s.beginGroup(n.owner);
    if (t.local) s.setValue("localBrowser", true);        // (an older version leaves it out: it has no host)
    else if (!n.own) s.setValue("link", siteKey(u8(t.o.siteName)));
    else writeFields(s, t.o);
    for (auto v = n.stored.constBegin(); v != n.stored.constEnd(); ++v) s.setValue(v.key(), v.value());
    s.setValue("title", t.title);
    s.setValue("color", t.o.color);
    s.setValue("remoteDir", u8(t.o.remoteDir));
    s.setValue("localDir", u8(t.o.localDir));
    s.endGroup();
  }
  s.sync();
}
// As it is stored, without reading what only the master password can read. False: an item of the keychain could not be moved; nothing was changed.
bool renameWorkspace(const QString & from, const QString & to)
{
  QSettings s; QWidget * top = QApplication::activeWindow();
  QMap<QString, QVariant> all; QList<secrets::Undo> undo;
  for (const QString & o : workspaceOwners(from))
  {
    const QString owner = "workspaces/" + to + "/" + o.section('/', -1);
    s.beginGroup(o); const QStringList keys = s.allKeys(); s.endGroup();
    for (const QString & k : keys)
    {
      QVariant v = s.value(o + "/" + k);
      if (std::any_of(std::begin(kSecretKeys), std::end(kSecretKeys), [&](const char * x) { return k == x; }) && secrets::isInKeychain(v.toString()))
      {
        bool ok = true; const QString plain = secrets::fromStored(o, k, v.toString(), top, &ok);
        const QString moved = ok ? secrets::toStored(owner, k, plain, s.value(o + "/user").toString() + "@" + s.value(o + "/host").toString(), top, &ok, &undo) : QString();
        if (!ok) { secrets::undoStored(undo); return false; }
        v = moved;
      }
      all[owner + "/" + k] = v;
    }
  }
  s.remove("workspaces/" + to);
  for (auto i = all.constBegin(); i != all.constEnd(); ++i) s.setValue(i.key(), i.value());
  s.sync();
  if (s.status() == QSettings::AccessError) { s.remove("workspaces/" + to); secrets::undoStored(undo); return false; }
  deleteWorkspace(from);
  return true;
}
QList<WorkspaceTab> loadWorkspace(const QString & name, bool passwords)
{
  QList<WorkspaceTab> r;
  QSettings s;
  s.beginGroup("workspaces/" + name);
  QStringList items = s.childGroups();
  items.sort();
  for (const QString & i : items)
  {
    WorkspaceTab t;
    s.beginGroup(i);
    const QString link = s.value("link").toString();
    const bool found = link.isEmpty() || loadSite(u8(sitelogic::nameOf(s8(link))), t.o, passwords);   // a site deleted since is left out
    t.local = s.value("localBrowser", false).toBool();
    if (link.isEmpty() && !t.local) { readFields(s, t.o); if (passwords) readSecrets(s, "workspaces/" + name + "/" + i, t.o); }
    t.title = s.value("title").toString();
    t.o.color = s.value("color", 0).toInt() & 0xFFFFFF;
    t.o.remoteDir = s8(s.value("remoteDir").toString());
    t.o.localDir = s8(s.value("localDir").toString());
    s.endGroup();
    if (found && (t.local || !t.o.host.empty())) r << t;
  }
  return r;
}

void deleteWorkspace(const QString & name)
{
  for (const QString & o : workspaceOwners(name)) secrets::forgetSite(o, QApplication::activeWindow());
  QSettings s; s.remove("workspaces/" + name); s.sync();
}
