//---------------------------------------------------------------------------
// secrets.h — where the passwords of saved sites (also tunnel and proxy passwords) are kept:
//   master password set   encrypted with a key derived from it, in the settings (the engine's
//                         AES-256 scheme, as WinSCP)
//   else, the keychain    (the default where there is one: the macOS Keychain, the desktop's keyring on
//                         Linux - keychain.h) one item per password - service "FreeSCP" /
//                         "FreeSCP proxy" / "FreeSCP tunnel" / "FreeSCP session token" /
//                         "FreeSCP encryption key", account = the site's name, shown as
//                         "FreeSCP: <site> (user@host)" in Keychain Access / Passwords and Keys
//   else                  as typed, in the settings (a 0600 file on Linux)
//
// On Linux the keyring may be missing (no desktop, an SSH session). While no password was ever put in
// one, that means "as typed", as always. Once it is in use ("security/keychainUsed"), a keyring that is
// missing is one that refuses: nothing is stored as typed because of it, until the user turns it off.
//
// Stored forms of a password in the settings:
//   ""               no password
//   "enc:<hex>"      encrypted with the master password
//   "keychain:"      in the keychain item of this site and field
//   "plain:<text>"   plain text that itself starts with "enc:", "keychain:" or "plain:"
//   anything else    plain text
// The master password itself is never in the settings. If the user wants it remembered ("security/masterRemembered"), it is an item of the
// keychain: service "FreeSCP master password".
// A password is never stored as plain text because the master password was not given or the
// keychain could not be written: the site is then not saved.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SECRETS_H
#define WINSCP_UIQT_SECRETS_H

#include <QList>
#include <QString>
#include <functional>

class QWidget;

namespace secrets {

// Is a master password set (QSettings "security/masterVerifier")?
bool masterEnabled();
// Does this system have a keychain that FreeSCP can use (it may not be running: Linux)?
bool keychainSupported();
// Is there a keychain to use?
bool keychainAvailable();
// The keychain is there (or in use and missing now) and not turned off ("security/useKeychain", default on).
bool keychainWanted();
// New passwords go to the keychain: wanted, and no master password set.
bool keychainEnabled();
QString keychainName();
// Turn the keychain on or off (Preferences > Security). Without a master password every stored
// password is moved (into the keychain / back into the settings as typed). All or nothing.
// `leaveThem` (off only): for a keychain that cannot be read any more - the passwords in it stay there.
bool setUseKeychain(bool on, QString * error, bool leaveThem = false);
// At start: passwords stored as typed are moved to the keychain when it is enabled - and open: nobody
// is asked to unlock a keyring just because FreeSCP starts.
void startup(QWidget * parent);
// One line for Preferences > Security: how the saved passwords are stored.
QString stateText();
// Can every stored password be read in this run: the master password, if one is set, was given,
// and the keychain did not refuse?
bool unlocked();
// Ask for the master password if it is needed and was not given yet. False if the user cancelled
// or it was wrong three times. Scripted runs take it from WINSCP_MASTER_PASSWORD and never ask.
bool unlock(QWidget * parent);
// Without a window (scripting): `ask` asks for the master password instead of the dialog, and nothing else is shown. False: not given.
void setConsole(const std::function<bool(const QString & prompt, QString & given)> & ask);
// Forget the master password given in this run (the next use asks again).
void lock();
// After the user cancelled the prompt (or the keychain refused) it is not tried again for every
// site until this is called - at the start of an action the user asked for.
void askAgain();

// `site`: the key of a saved site, or "workspaces/<name>/<number>" for a tab of a workspace that is none.
// The password of `site`'s field `key` ("pass", "proxyPass", "tunnelPass", "s3Token", "encryptKey", "ftpAccount", "certPass") in the form it is to be
// stored in; with the keychain enabled this writes the item (and an empty password deletes it).
// `who` ("user@host") is shown in Keychain Access. `ok` = false (and an empty result) if it cannot
// be protected: the caller must NOT fall back to storing plain text.
// `undo` collects what the items held before: if a later password of the same site cannot be stored,
// the site is not saved, and undoStored puts them back.
struct Undo { QString site, key, who; bool had; QString plain; };
QString toStored(const QString & site, const QString & key, const QString & plain, const QString & who,
                 QWidget * parent, bool * ok, QList<Undo> * undo = nullptr);
void undoStored(const QList<Undo> & undo);
// The password of a stored value. `ok` = false if it could not be read (master password not given,
// keychain refused); the result is then empty. A keychain item that is gone gives no password.
QString fromStored(const QString & site, const QString & key, const QString & stored, QWidget * parent, bool * ok);
// Is this stored value one that may not be readable in this run (encrypted, or in the keychain)?
bool isProtected(const QString & stored);
bool isInKeychain(const QString & stored);
// The site is deleted (or renamed - after the new name was saved): its keychain items go too.
void forgetSite(const QString & site, QWidget * parent);
void forgetItem(const QString & site, const QString & key, QWidget * parent);       // one of them, whatever the settings say

// Set, change or remove the master password. Every saved site is rewritten in the new form; if any
// existing value cannot be read nothing is changed and `error` says so. `current` is checked
// against the present master password (ignored when none is set). Removing it moves the passwords
// to the keychain when that is wanted, otherwise back to plain text.
bool setMaster(const QString & current, const QString & newPassword, QString * error);
bool removeMaster(const QString & current, QString * error);

// Remembering the master password, so that it is not asked for at every start: in the keychain and nowhere else, only if the user wants it
// (off by default). It protects the passwords then as well as the keychain does, not better.
bool canRememberMaster(QString * why = nullptr);        // is there a keychain to keep it in?
bool masterRemembered();
bool setMasterRemembered(bool on, QWidget * parent, QString * error);        // on: asks for it if it was not given yet. Off: deleted

// The dialog of Preferences > Security: set / change / remove. Returns true if something changed.
bool showMasterPasswordDialog(QWidget * parent);

} // namespace secrets

#endif
