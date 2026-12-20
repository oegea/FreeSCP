//---------------------------------------------------------------------------
// keychain.h — secrets kept in the system's keychain (macOS: the login keychain, through the
// Security framework). secrets.cpp keeps there the password of each saved site (one item per
// password), so that they are protected without a master password.
//
// Which keychain (FREESCP_KEYCHAIN):
//   unset      the user's default (login) keychain - except in scripted / offscreen runs, which
//              never touch the user's keychain: there it is off unless a file is named
//   "off"      none (the passwords are stored as before)
//   "default"  the login keychain, also in a scripted run (a manual check of the real thing)
//   <path>     that keychain file (tests: `security create-keychain`), unlocked beforehand
// Elsewhere than macOS: none, for now (Linux: libsecret later).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_KEYCHAIN_H
#define WINSCP_UIQT_KEYCHAIN_H

#include <QByteArray>
#include <QString>

namespace keychain {

// Is there a keychain to use?
bool available();
// "the macOS Keychain", or the test keychain's file.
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
// Failed: the keychain refused (locked and not unlocked, access denied, ...); `error` says why.
Result read(const Item & item, QByteArray & secret, QString * error);
// Store (add, or replace - label and description too).
bool write(const Item & item, const QByteArray & secret, QString * error);
// Delete the item; true also when there was none.
bool remove(const Item & item, QString * error);

} // namespace keychain

#endif
