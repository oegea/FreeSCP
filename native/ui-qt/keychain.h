//---------------------------------------------------------------------------
// keychain.h — secrets kept by the system. One interface, two back ends:
//   keychain.cpp  macOS: the login keychain, through the Security framework
//   keyring.cpp   Linux: the desktop's keyring (GNOME Keyring, KWallet, KeePassXC), through the
//                 freedesktop Secret Service on the session bus
// secrets.cpp keeps there the password of each saved site (one item per password), so that they are
// protected without a master password.
//
// Which one (FREESCP_KEYCHAIN):
//   unset      the user's own - except in scripted / offscreen runs, which never touch it: there it is
//              off unless one is named
//   "off"      none (the passwords are stored as before)
//   "default"  the user's own, also in a scripted run (a manual check of the real thing)
//   <other>    macOS: that keychain file (tests: `security create-keychain`), unlocked beforehand
//              Linux: the Secret Service on the message bus with that address (tests: their own bus)
// A scripted run never makes the system ask (unlock, allow access): that counts as refused.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_KEYCHAIN_H
#define WINSCP_UIQT_KEYCHAIN_H

#include <QByteArray>
#include <QString>

namespace keychain {

// May this run use one at all (see above)? Says nothing about whether it is there.
bool configured();
// Is it there? macOS: as configured(). Linux: a service that answers and has a default keyring; once
// it was there it counts as there for the rest of the run, so that one that goes away is an error and
// not a reason to store passwords as typed. `why` says what is missing.
bool available(QString * why = nullptr);
// Can it be written now without asking the user to unlock it?
bool openNow();
// Look again for a service that was missing or did not answer (it is not tried at every call).
void retry();
// "the macOS Keychain", "the desktop's keyring", or the test keychain's file.
QString describe();

// One generic password item: (service, account) identify it; label ("Name" in Keychain Access) and
// description ("Kind") are what the user sees.
struct Item
{
  QString service;
  QString account;
  QString label;
  QString description;
};

enum class Result { Found, NotFound, Failed };
// NotFound: it could be looked for and is not there; with an `error`, a second keyring that is locked may
// still have it (Linux). Failed: the keychain refused or cannot be reached
// (locked and not unlocked, access denied, ...); `error` says why.
Result read(const Item & item, QByteArray & secret, QString * error);
// Store (add, or replace - label and description too).
bool write(const Item & item, const QByteArray & secret, QString * error);
// Delete the item; true also when there was none.
bool remove(const Item & item, QString * error);

} // namespace keychain

#endif
