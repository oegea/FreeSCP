//---------------------------------------------------------------------------
// secrets.cpp — see secrets.h.
//---------------------------------------------------------------------------
#include "secrets.h"

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

#include "enginebridge.h"
#include "keychain.h"
#include "uicommon.h"

namespace {

QString gMaster;            // the master password given in this run
bool gHaveMaster = false;
QString gMasterOf;           // the verifier it was checked against
bool gDeclined = false;     // the user cancelled the prompt: do not ask again until askAgain()
bool gKeychainFailed = false;  // the keychain refused in this run: not tried again until askAgain()
bool gKeychainRefusedWrite = false;  // ...it did not store or delete: the same, but reading goes on
bool gKeychainWarned = false;  // ...and the user was told once
bool gLeftWarned = false;      // the user was told once that an item could not be deleted
bool gKeychainLost = false;    // a password could not be read in this run (until one is read again):
                               // a form filled now lacks it - saving it must not delete the item

std::function<bool(const QString &, QString &)> gConsole;      // see setConsole

const char * const kVerifierKey = "security/masterVerifier";
const char * const kUseKeychainKey = "security/useKeychain";
const char * const kKeychainUsedKey = "security/keychainUsed";   // a password was put in it: see secrets.h
const char * const kRememberedKey = "security/masterRemembered";     // ...by the keychain, as the user wants it
const char * const kKeychainMarker = "keychain:";
const QStringList kPasswordKeys = { "pass", "proxyPass", "tunnelPass", "s3Token", "encryptKey", "ftpAccount", "certPass" };

// Who has passwords: a saved site (by its key, which has no "/"), or a tab of a workspace that is no saved site ("workspaces/<name>/<number>").
QString groupOf(const QString & owner) { return owner.contains('/') ? owner : "sites/" + owner; }
bool isSite(const QString & owner) { return !owner.contains('/'); }
QStringList owners(QSettings & s)
{
  s.beginGroup("sites"); QStringList all = s.childGroups(); s.endGroup();
  s.beginGroup("workspaces"); const QStringList names = s.childGroups(); s.endGroup();
  for (const QString & w : names)
  {
    const QString group = "workspaces/" + w;
    s.beginGroup(group); const QStringList tabs = s.childGroups(); s.endGroup();
    for (const QString & t : tabs) all << group + "/" + t;
  }
  return all;
}

QString verifier() { return QSettings().value(kVerifierKey).toString(); }

//--- keychain items ------------------------------------------------------------
// One item per stored password. The service names the field (and the settings store, when it is
// not the user's normal one - the tests' stores never share the user's items); the account is the
// site's name.
QString keychainService(const QString & key)
{
  QString service = "FreeSCP";
  if (key == "proxyPass") service += " proxy";
  else if (key == "tunnelPass") service += " tunnel";
  else if (key == "s3Token") service += " session token";
  else if (key == "encryptKey") service += " encryption key";
  else if (key == "ftpAccount") service += " FTP account";
  else if (key == "certPass") service += " client certificate";
  const QString org = QCoreApplication::organizationName();
  if (org != "WinSCP-native-port") service += " [" + org + "]";
  return service;
}

keychain::Item masterItem()
{
  keychain::Item item;
  item.service = "FreeSCP master password";
  if (const QString org = QCoreApplication::organizationName(); org != "WinSCP-native-port") item.service += " [" + org + "]";
  item.account = "master password"; item.label = "FreeSCP: master password"; item.description = "FreeSCP master password";
  return item;
}

keychain::Item keychainItem(const QString & site, const QString & key, const QString & who)
{
  keychain::Item item;
  item.service = keychainService(key);
  item.account = site;
  const QString what = (key == "proxyPass") ? " - proxy" : (key == "tunnelPass") ? " - SSH tunnel" : (key == "s3Token") ? " - session token" : (key == "encryptKey") ? " - encryption key" : (key == "ftpAccount") ? " - FTP account" : (key == "certPass") ? " - client certificate" : "";
  // English in every language: they name an item that is there already
  item.label = "FreeSCP: " + QString(site).replace("%2F", "/") + what + (who.isEmpty() ? QString() : " (" + who + ")");
  item.description = "FreeSCP saved site password";
  return item;
}

bool keychainWrite(const keychain::Item & item, const QString & plain, QString * error)
{
  if (!keychain::write(item, plain.toUtf8(), error)) return false;
  QSettings s;
  if (!s.value(kKeychainUsedKey, false).toBool()) s.setValue(kKeychainUsedKey, true);
  return true;
}

QString capital(QString text) { if (!text.isEmpty()) text[0] = text[0].toUpper(); return text; }
// For a sentence of its own: "The keyring is locked."
QString sentence(const QString & said)
{
  const QString text = capital(said);
  if (text.isEmpty()) return text;
  return text.endsWith('.') ? text : text + ".";
}

// "user@host" of a stored site's field, for the item's label.
QString storedWho(const QSettings & s, const QString & site, const QString & key)
{
  const QString prefix = (key == "proxyPass") ? "proxy" : (key == "tunnelPass") ? "tunnel" : "";
  const QString user = s.value(site + "/" + (prefix.isEmpty() ? QString("user") : prefix + "User")).toString();
  const QString host = s.value(site + "/" + (prefix.isEmpty() ? QString("host") : prefix + "Host")).toString();
  if (host.isEmpty()) return user;
  return user.isEmpty() ? host : user + "@" + host;
}

void keychainRefused(const QString & error, QWidget * parent)
{
  gKeychainFailed = true;
  gKeychainLost = true;
  fprintf(stderr, "[keychain] %s\n", error.toUtf8().constData());
  if (!gKeychainWarned && !gConsole && !uiScripted())
    appWarning(parent, T("Saved passwords"), T("The saved password could not be read from %1. Type the password when you connect.\n\n%2",
                                                keychain::configured() ? keychain::describe() : T("the keychain"), sentence(error)));
  gKeychainWarned = true;
}

// Delete an item. If the keychain refuses, the password stays in it: said once, not asked for every site.
void removeItem(const keychain::Item & item, QWidget * parent)
{
  QString error;
  if (gKeychainFailed || gKeychainRefusedWrite) error = T("it refused a moment ago");
  else if (keychain::remove(item, &error)) return;
  gKeychainRefusedWrite = true;
  fprintf(stderr, "[keychain] the item \"%s\" was not deleted: %s\n", item.label.toUtf8().constData(), error.toUtf8().constData());
  if (!gLeftWarned && !gConsole && !uiScripted())
    appWarning(parent, T("Saved passwords"), T("A password that is not needed any more could not be deleted from %1. You can delete it there (\"%2\").\n\n%3", keychain::describe(), item.label, sentence(error)));
  gLeftWarned = true;
}

//--- stored forms -----------------------------------------------------------------
enum class Form { Plain, Master, Keychain };
Form formOf(const QString & stored)
{
  if (stored.startsWith("enc:")) return Form::Master;
  if (stored == kKeychainMarker) return Form::Keychain;
  return Form::Plain;
}

QString escapePlain(const QString & plain)
{
  if (plain.isEmpty()) return QString();
  const bool looksTagged = plain.startsWith("enc:") || plain.startsWith(kKeychainMarker) || plain.startsWith("plain:");
  return looksTagged ? "plain:" + plain : plain;
}
QString unescapePlain(const QString & stored) { return stored.startsWith("plain:") ? stored.mid(6) : stored; }

//--- moving every stored password to another form ------------------------------------
// Target `to` (with `newMaster` for Form::Master); values already in the target form are left alone
// unless `all` (a new master password re-encrypts everything). Reads with the master password
// `oldMaster` if `haveOld`. All or nothing: the settings change only when every value was read and
// every keychain item written; the old keychain items are deleted last.
bool recodeAll(Form to, const QString & newMaster, bool haveOld, const QString & oldMaster, bool all, QString * error)
{
  struct Change { QString site, key, path, plain, who; Form from; };
  QSettings s;
  QList<Change> changes;
  for (const QString & site : owners(s))
    for (const QString & key : kPasswordKeys)
    {
      const QString path = groupOf(site) + "/" + key;
      const QString stored = s.value(path).toString();
      if (stored.isEmpty()) continue;
      const Form from = formOf(stored);
      if ((from == to) && !all) continue;
      Change c{ site, key, path, QString(), storedWho(s, groupOf(site), key), from };
      if (from == Form::Plain) c.plain = unescapePlain(stored);
      else if (from == Form::Master)
      {
        std::string plain;
        if (!haveOld || !engine::unprotectSecret(s8(stored.mid(4)), s8(oldMaster), plain))
        {
          if (error) *error = T("The password stored for the site \"%1\" cannot be decrypted with the current master password. Nothing was changed.", QString(site).replace("%2F", "/"));
          return false;
        }
        c.plain = u8(plain);
      }
      else
      {
        QByteArray secret; QString err;
        const keychain::Result r = keychain::read(keychainItem(site, key, c.who), secret, &err);
        if (r == keychain::Result::Failed)
        {
          if (error) *error = T("The password of the site \"%1\" cannot be read from %2: %3. Nothing was changed.", QString(site).replace("%2F", "/"), keychain::describe(), err);
          return false;
        }
        // An item that is gone: no password, as it already was. The marker stays: it may be in another
        // keyring than the one that answers today.
        if (r == keychain::Result::NotFound) continue;
        c.plain = QString::fromUtf8(secret);
      }
      changes.append(c);
    }
  // the new keychain items first: if one cannot be written, nothing has changed yet
  QList<keychain::Item> written;
  QList<QPair<QString, QString>> values;
  for (const Change & c : changes)
  {
    QString value;
    if (c.plain.isEmpty()) value = QString();
    else if (to == Form::Master) value = "enc:" + u8(engine::protectSecret(s8(c.plain), s8(newMaster)));
    else if (to == Form::Plain) value = escapePlain(c.plain);
    else
    {
      const keychain::Item item = keychainItem(c.site, c.key, c.who);
      QString err;
      bool stored = keychainWrite(item, c.plain, &err);
      if (stored)
      {
        written.append(item);
        // the only copy from now on: it must come back as it went in
        QByteArray back;
        stored = (keychain::read(item, back, &err) == keychain::Result::Found) && (back == c.plain.toUtf8());
        if (!stored && err.isEmpty()) err = T("it does not come back as it was stored");
      }
      if (!stored)
      {
        for (const keychain::Item & w : written) keychain::remove(w, nullptr);
        if (error) *error = T("The password of the site \"%1\" cannot be stored in %2: %3. Nothing was changed.", QString(c.site).replace("%2F", "/"), keychain::describe(), err);
        return false;
      }
      value = kKeychainMarker;
    }
    values.append(qMakePair(c.path, value));
  }
  for (const auto & v : values)
  {
    if (v.second.isEmpty()) s.remove(v.first); else s.setValue(v.first, v.second);
  }
  s.sync();
  if (s.status() != QSettings::NoError)      // the keychain may hold the only copy
  {
    if (error) *error = T("The settings could not be written. Nothing was deleted from %1.", keychain::configured() ? keychain::describe() : T("the keychain"));
    return false;
  }
  if (to != Form::Keychain)
    for (const Change & c : changes)
      if (c.from == Form::Keychain) keychain::remove(keychainItem(c.site, c.key, QString()), nullptr);
  return true;
}

bool anyStoredAs(Form form)
{
  QSettings s;
  for (const QString & site : owners(s))
    for (const QString & key : kPasswordKeys)
    {
      const QString stored = s.value(groupOf(site) + "/" + key).toString();
      if (!stored.isEmpty() && formOf(stored) == form) return true;
    }
  return false;
}

bool rememberMaster(const QString & master, QString * error)
{
  QString why;
  if (!keychain::available(&why)) { if (error) *error = sentence(why); return false; }
  QByteArray back;
  bool ok = keychain::write(masterItem(), master.toUtf8(), &why);
  if (ok && (keychain::read(masterItem(), back, &why) != keychain::Result::Found || back != master.toUtf8())) { ok = false; if (why.isEmpty()) why = T("it does not come back as it was stored"); }
  if (!ok) { keychain::remove(masterItem(), nullptr); if (error) *error = sentence(why); }
  QSettings s; if (ok) s.setValue(kRememberedKey, true); else s.remove(kRememberedKey);
  s.sync();
  return ok;
}
void forgetMaster(QWidget * parent)
{
  QSettings s;
  if (!s.contains(kRememberedKey)) return;
  s.remove(kRememberedKey); s.sync();
  if (keychain::configured()) removeItem(masterItem(), parent);
}
// The remembered one, if there is one and it is right. `why`: it could not be read.
bool recallMaster(const QString & verifier, QWidget * parent, QString * why)
{
  if (!QSettings().value(kRememberedKey, false).toBool()) return false;
  QByteArray secret; QString error;
  const keychain::Result r = keychain::read(masterItem(), secret, &error);
  if (r == keychain::Result::Found)
  {
    const QString master = QString::fromUtf8(secret);
    if (engine::masterVerify(s8(master), s8(verifier))) { gMaster = master; gHaveMaster = true; return true; }
    fprintf(stderr, "[master] the remembered master password is not the present one: deleted\n");
    forgetMaster(parent);
  }
  else if (r == keychain::Result::Failed || !error.isEmpty()) { *why = sentence(error); fprintf(stderr, "[master] the remembered master password could not be read: %s\n", error.toUtf8().constData()); }
  else forgetMaster(parent);                 // (deleted by somebody else)
  return false;
}

// Asks for it. False: cancelled.
bool askMaster(QWidget * parent, const QString & text, QString & given, bool & remember)
{
  QDialog d(parent); d.setWindowTitle(T("Master password"));
  auto * lay = new QVBoxLayout(&d);
  auto * label = new QLabel(text); label->setTextFormat(Qt::PlainText); label->setWordWrap(true); label->setMinimumWidth(380); lay->addWidget(label);
  auto * edit = new QLineEdit; edit->setEchoMode(QLineEdit::Password); edit->setObjectName("master"); label->setBuddy(edit); lay->addWidget(edit);
  QString why; const bool can = secrets::canRememberMaster(&why);
  auto * keep = new QCheckBox(can ? T("&Remember it in %1", keychain::describe()) : T("&Remember it")); keep->setObjectName("remember"); keep->setChecked(can && remember); keep->setEnabled(can);
  lay->addWidget(keep);
  if (!can)
  {
    auto * hint = new QLabel(T("It would have to be kept in a keychain. %1", why));
    hint->setWordWrap(true); hint->setStyleSheet("color: gray;"); lay->addWidget(hint);
  }
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel); lay->addWidget(bb);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept); QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  edit->setFocus();
  if (execDialog(d, "masterprompt") != QDialog::Accepted) return false;
  given = edit->text(); if (can) remember = keep->isChecked();       // (a keychain that is missing now: it stays as the user wanted it)
  return true;
}

} // namespace

namespace secrets {

bool canRememberMaster(QString * why)
{
  QString said;
  const bool can = keychain::available(&said);
  if (!can && why) *why = sentence(said);
  return can;
}
bool masterRemembered() { return masterEnabled() && QSettings().value(kRememberedKey, false).toBool(); }
bool setMasterRemembered(bool on, QWidget * parent, QString * error)
{
  if (!on) { askAgain(); forgetMaster(parent); return true; }
  if (!masterEnabled() || !canRememberMaster(error)) return false;
  askAgain();
  if (!unlock(parent)) return false;
  return masterRemembered() || rememberMaster(gMaster, error);
}

bool masterEnabled() { return !verifier().isEmpty(); }
bool keychainSupported() { return keychain::configured(); }
bool keychainAvailable() { return keychain::available(); }
bool keychainWanted()
{
  const QSettings s;
  return keychain::configured() && s.value(kUseKeychainKey, true).toBool()
      && (s.value(kKeychainUsedKey, false).toBool() || anyStoredAs(Form::Keychain) || keychain::available());
}
bool keychainEnabled() { return keychainWanted() && !masterEnabled(); }
QString keychainName() { return keychain::describe(); }
bool unlocked() { return (!masterEnabled() || gHaveMaster) && !gKeychainLost; }
void lock() { gMaster.clear(); gHaveMaster = false; gDeclined = false; }
void askAgain() { gDeclined = false; gKeychainFailed = false; gKeychainRefusedWrite = false; keychain::retry(); }
bool isProtected(const QString & stored) { return formOf(stored) != Form::Plain; }
bool isInKeychain(const QString & stored) { return formOf(stored) == Form::Keychain; }

QString stateText()
{
  if (masterEnabled()) return T("A master password is set: the saved passwords are stored encrypted with it.");
  QString why;
  if (keychainWanted())
  {
    if (!keychain::available(&why))
      return T("The saved passwords are kept in %1, which cannot be used now. %2", keychain::describe(), sentence(why));
#ifdef Q_OS_MACOS
    return T("The saved passwords are kept in %1, one item per site (see Keychain Access).", keychain::describe());
#else
    return T("The saved passwords are kept in %1, one item per site.", keychain::describe())
           + (anyStoredAs(Form::Plain) ? " " + T("Some are still stored unprotected, as typed: they are moved when FreeSCP starts and the keyring is unlocked.") : "");
#endif
  }
  const QString plain = T("No master password is set: the saved passwords are stored unprotected, as typed.");
  if (keychain::configured() && !keychain::available(&why))
    return plain + " " + capital(T("%1 cannot be used.", keychain::describe())) + " " + sentence(why);
  return plain;
}

void startup(QWidget * parent)
{
  // Passwords saved as typed (an older version, or with the keychain turned off before): into the
  // keychain, once.
  if (!anyStoredAs(Form::Plain) || !keychainEnabled()) return;
  if (!keychain::openNow())
  {
    fprintf(stderr, "[keychain] the saved passwords stay as they were: %s is locked or missing\n", keychain::describe().toUtf8().constData());
    return;                  // Preferences > Security says so; no question at every start
  }
  QString error;
  if (recodeAll(Form::Keychain, QString(), false, QString(), false, &error))
    fprintf(stderr, "[keychain] the saved passwords were moved to %s\n", keychain::describe().toUtf8().constData());
  else
  {
    fprintf(stderr, "[keychain] the saved passwords stay as they were: %s\n", error.toUtf8().constData());
    if (!uiScripted())
      appWarning(parent, T("Saved passwords"), T("The passwords of the saved sites could not be moved to %1, they are stored as before.\n\n%2", keychain::describe(), error));
    keychain::retry();
  }
}

void setConsole(const std::function<bool(const QString &, QString &)> & ask) { gConsole = ask; }

bool unlock(QWidget * parent)
{
  { QSettings fresh; fresh.sync(); }
  const QString v = verifier();
  // Another window of FreeSCP has set a new one: what is encrypted with the old one now could never be read again
  if (gHaveMaster && v != gMasterOf && !v.isEmpty() && !engine::masterVerify(s8(gMaster), s8(v))) { gMaster.clear(); gHaveMaster = false; }
  gMasterOf = v;
  if (v.isEmpty() || gHaveMaster) return true;
  if (!qEnvironmentVariableIsEmpty("WINSCP_MASTER_PASSWORD"))      // scripted runs
  {
    const QString given = qEnvironmentVariable("WINSCP_MASTER_PASSWORD");
    if (engine::masterVerify(s8(given), s8(v))) { gMaster = given; gHaveMaster = true; return true; }
    fprintf(stderr, "[master] the master password given is wrong\n");
    return false;
  }
  if (gDeclined) return false;
  QString lost;
  if (recallMaster(v, parent, &lost)) return true;
  if (gConsole)
  {
    for (int attempt = 0; attempt < 3; ++attempt)
    {
      QString given;
      if (!gConsole(attempt == 0 ? T("Master password:") : T("That is not the master password.") + " " + T("Master password:"), given)) break;
      if (engine::masterVerify(s8(given), s8(v))) { gMaster = given; gHaveMaster = true; return true; }
    }
    fprintf(stderr, "%s\n", T("The master password is needed for the passwords of the saved sites, and was not given.").toUtf8().constData());
    gDeclined = true;
    return false;
  }
  if (uiScripted() && !qEnvironmentVariable("WINSCP_DIALOG_ACCEPT").split(',').contains("masterprompt")) { fprintf(stderr, "[master] the master password is needed and was not given\n"); return false; }
  if (!lost.isEmpty()) lost = T("The remembered master password could not be read from %1. %2", keychain::describe(), lost) + "\n\n";
  const bool was = masterRemembered(); bool remember = was;
  for (int attempt = 0; attempt < 3; ++attempt)
  {
    QString given;
    const bool okIn = askMaster(parent,
      attempt == 0 ? lost + T("The passwords of the saved sites are protected.\n\n&Master password:")
                   : T("That is not the master password.\n\n&Master password:"), given, remember);
    if (!okIn) { gDeclined = true; return false; }
    if (!engine::masterVerify(s8(given), s8(v))) continue;
    gMaster = given; gHaveMaster = true;
    QString error;
    if (remember && (!was || canRememberMaster()) && !rememberMaster(given, &error))
      appWarning(parent, T("Master password"), T("The master password could not be stored in %1. It is not remembered: you will be asked for it again at the next start.\n\n%2", keychain::describe(), error));
    else if (!remember && was) forgetMaster(parent);
    return true;
  }
  appMessage(parent, T("Master password"), T("The master password was wrong three times."));
  gDeclined = true;
  return false;
}

QString toStored(const QString & site, const QString & key, const QString & plain, const QString & who,
                 QWidget * parent, bool * ok, QList<Undo> * undo)
{
  if (ok) *ok = true;
  if (masterEnabled())
  {
    if (plain.isEmpty()) return QString();
    if (!unlock(parent)) { if (ok) *ok = false; return QString(); }
    return "enc:" + u8(engine::protectSecret(s8(plain), s8(gMaster)));
  }
  if (keychainWanted())
  {
    const keychain::Item item = keychainItem(site, key, who);
    QString error;
    const bool had = isInKeychain(QSettings().value(groupOf(site) + "/" + key).toString());
    if (plain.isEmpty() && !had) return QString();        // nothing to store or delete: the keychain is not needed
    const bool refused = gKeychainFailed || gKeychainRefusedWrite;
    QByteArray old;
    const keychain::Result before = (undo == nullptr) || !had || refused ? keychain::Result::NotFound : keychain::read(item, old, &error);
    // only what was changed is put back later: anything else would make a keyring that refused ask again
    auto changed = [&] { if (undo && !refused && (before != keychain::Result::Failed)) undo->append({ site, key, who, before == keychain::Result::Found, QString::fromUtf8(old) }); };
    if (plain.isEmpty()) { changed(); removeItem(item, parent); return QString(); }
    // refused a moment ago (an import saves many sites): not asked again for each
    if (refused) { if (ok) *ok = false; return QString(); }
    if ((before != keychain::Result::Failed) && keychainWrite(item, plain, &error)) { changed(); return kKeychainMarker; }
    gKeychainRefusedWrite = true;
    // never as plain text because the keychain refused: the site is not saved
    fprintf(stderr, "[keychain] %s\n", error.toUtf8().constData());
    if (!uiScripted())
      appMessage(parent, T("Saved passwords"), !isSite(site) ? T("The passwords of the workspace could not be stored in %1. You are asked for them when you connect.\n\n%2", keychain::describe(), sentence(error)) : T("The password could not be stored in %1, so the site was not saved.\n\n%2\n\nTo store passwords without it, turn it off in Preferences > Security.", keychain::describe(), sentence(error)));
    if (ok) *ok = false;
    return QString();
  }
  return escapePlain(plain);
}

void undoStored(const QList<Undo> & undo)
{
  for (const Undo & u : undo)
  {
    const keychain::Item item = keychainItem(u.site, u.key, u.who);
    QString error;
    if (!(u.had ? keychain::write(item, u.plain.toUtf8(), &error) : keychain::remove(item, &error)))
      fprintf(stderr, "[keychain] the item \"%s\" could not be put back: %s\n", item.label.toUtf8().constData(), error.toUtf8().constData());
  }
}

QString fromStored(const QString & site, const QString & key, const QString & stored, QWidget * parent, bool * ok)
{
  if (ok) *ok = true;
  switch (formOf(stored))
  {
    case Form::Plain: return unescapePlain(stored);
    case Form::Master:
    {
      if (!unlock(parent)) { if (ok) *ok = false; return QString(); }
      std::string plain;
      if (engine::unprotectSecret(s8(stored.mid(4)), s8(gMaster), plain)) return u8(plain);
      if (ok) *ok = false;
      return QString();
    }
    case Form::Keychain:
    default:
    {
      if (gKeychainFailed) { gKeychainLost = true; if (ok) *ok = false; return QString(); }
      QByteArray secret; QString error;
      switch (keychain::read(keychainItem(site, key, QString()), secret, &error))
      {
        case keychain::Result::Found: gKeychainLost = false; return QString::fromUtf8(secret);
        case keychain::Result::NotFound:
          if (!error.isEmpty()) { keychainRefused(error, parent); if (ok) *ok = false; return QString(); }
          fprintf(stderr, "[keychain] no item for the site \"%s\" (%s): no password\n", site.toUtf8().constData(), key.toUtf8().constData());
          return QString();
        default:
          keychainRefused(error, parent);
          if (ok) *ok = false;
          return QString();
      }
    }
  }
}

void forgetItem(const QString & site, const QString & key, QWidget * parent) { if (keychain::configured()) removeItem(keychainItem(site, key, QString()), parent); }
void forgetSite(const QString & site, QWidget * parent)
{
  if (!keychain::configured()) return;
  QSettings s;
  for (const QString & key : kPasswordKeys)
    if (isInKeychain(s.value(groupOf(site) + "/" + key).toString()))
      removeItem(keychainItem(site, key, QString()), parent);
}

bool setMaster(const QString & current, const QString & newPassword, QString * error)
{
  if (newPassword.isEmpty()) { if (error) *error = T("The master password cannot be empty."); return false; }
  const bool had = masterEnabled();
  if (had && !engine::masterVerify(s8(current), s8(verifier()))) { if (error) *error = T("The current master password is wrong."); return false; }
  askAgain();
  if (!recodeAll(Form::Master, newPassword, had, current, true, error)) return false;
  QSettings s; s.setValue(kVerifierKey, u8(engine::masterVerifier(s8(newPassword)))); s.sync();
  gMaster = newPassword; gHaveMaster = true;
  if (QString why; s.value(kRememberedKey, false).toBool() && !rememberMaster(newPassword, &why))
  {
    fprintf(stderr, "[master] the new master password is not remembered: %s\n", why.toUtf8().constData());
    if (!uiScripted()) appWarning(QApplication::activeWindow(), T("Master password"), T("The master password could not be stored in %1. It is not remembered: you will be asked for it again at the next start.\n\n%2", keychain::describe(), why));
  }
  return true;
}

bool removeMaster(const QString & current, QString * error)
{
  if (!masterEnabled()) return true;
  if (!engine::masterVerify(s8(current), s8(verifier()))) { if (error) *error = T("The current master password is wrong."); return false; }
  if (!recodeAll(keychainWanted() ? Form::Keychain : Form::Plain, QString(), true, current, true, error)) return false;
  QSettings s; s.remove(kVerifierKey); s.sync();
  forgetMaster(QApplication::activeWindow());
  lock();
  return true;
}

bool setUseKeychain(bool on, QString * error, bool leaveThem)
{
  askAgain();
  QString why;
  if (!keychain::configured() || (on && !keychain::available(&why)))
  {
    if (error) *error = T("No keychain is available.") + (why.isEmpty() ? QString() : " " + sentence(why));
    return false;
  }
  if (!masterEnabled() && !(leaveThem && !on) && !recodeAll(on ? Form::Keychain : Form::Plain, QString(), false, QString(), false, error)) return false;
  QSettings s; s.setValue(kUseKeychainKey, on); if (!on) s.remove(kKeychainUsedKey); s.sync();
  return true;
}

bool showMasterPasswordDialog(QWidget * parent)
{
  const bool had = masterEnabled();
  QDialog d(parent);
  d.setWindowTitle(had ? T("Change master password") : T("Set master password"));
  auto * lay = new QVBoxLayout(&d);
  auto * intro = new QLabel(had
    ? (keychainWanted() ? T("Enter the current master password, and a new one - or tick \"Remove\" to keep the passwords in %1 again.", keychain::describe())
                        : T("Enter the current master password, and a new one - or tick \"Remove\" to store the passwords unprotected again."))
    : T("The passwords of your saved sites (also tunnel and proxy passwords) will be stored encrypted with AES-256, "
      "with a key made from this master password. You are asked for it once each time FreeSCP starts and a saved "
      "password is needed.\n\nThere is no way to recover the saved passwords if you forget it."));
  intro->setWordWrap(true); intro->setMinimumWidth(420);
  lay->addWidget(intro);
  auto * form = new QFormLayout;
  auto * cur = new QLineEdit; cur->setEchoMode(QLineEdit::Password); cur->setObjectName("current");
  auto * pw1 = new QLineEdit; pw1->setEchoMode(QLineEdit::Password); pw1->setObjectName("new");
  auto * pw2 = new QLineEdit; pw2->setEchoMode(QLineEdit::Password); pw2->setObjectName("confirm");
  if (had) form->addRow(T("&Current master password:"), cur); else cur->hide();
  form->addRow(T("&New master password:"), pw1);
  form->addRow(T("&Repeat it:"), pw2);
  lay->addLayout(form);
  auto * remove = new QCheckBox(keychainWanted() ? T("Re&move the master password (keep the passwords in the keychain instead)")
                                                 : T("Re&move the master password (store passwords unprotected)")); remove->setObjectName("remove");
  remove->setVisible(had);
  lay->addWidget(remove);
  QObject::connect(remove, &QCheckBox::toggled, &d, [pw1, pw2](bool on) { pw1->setEnabled(!on); pw2->setEnabled(!on); });
  auto * bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  bb->button(QDialogButtonBox::Ok)->setObjectName("dialogOk");
  lay->addWidget(bb);
  bool changed = false;
  QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
  QObject::connect(bb, &QDialogButtonBox::accepted, &d, [&] {
    QString error;
    if (had && remove->isChecked())
    {
      if (!removeMaster(cur->text(), &error)) { appMessage(&d, d.windowTitle(), error); return; }
    }
    else
    {
      if (pw1->text().isEmpty()) { appMessage(&d, d.windowTitle(), T("Enter the new master password.")); pw1->setFocus(); return; }
      if (pw1->text() != pw2->text()) { appMessage(&d, d.windowTitle(), T("The two passwords are not the same.")); pw2->setFocus(); return; }
      if (!setMaster(cur->text(), pw1->text(), &error)) { appMessage(&d, d.windowTitle(), error); return; }
    }
    changed = true;
    d.accept();
  });
  (had ? cur : pw1)->setFocus();
  execDialog(d, "masterpassword");
  return changed;
}

} // namespace secrets
