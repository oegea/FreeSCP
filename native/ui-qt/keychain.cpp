//---------------------------------------------------------------------------
// keychain.cpp — see keychain.h.
//
// macOS: generic password items (class kSecClassGenericPassword) in the file-based login keychain.
// Each item's access list names the application that created it, so FreeSCP reads it without a
// question; another program gets the system's "wants to use your confidential information" prompt.
// (A signed release keeps that identity across updates; a binary that is rebuilt and not signed
// with the same identity is asked once per item - "Always Allow".)
//---------------------------------------------------------------------------
#include "keychain.h"

#include <QtGlobal>
#include "uicommon.h"

#ifdef Q_OS_MACOS
#include <Security/Security.h>
#include <CoreFoundation/CoreFoundation.h>
#endif

namespace {

enum class Backend { None, Default, File };
Backend backend(QString * file)
{
#ifdef Q_OS_MACOS
  const QString env = qEnvironmentVariable("FREESCP_KEYCHAIN");
  if (env == "off") return Backend::None;
  if (env == "default") return Backend::Default;     // the login keychain also in a scripted run (manual checks)
  if (!env.isEmpty()) { if (file) *file = env; return Backend::File; }
  return uiScripted() ? Backend::None : Backend::Default;
#else
  Q_UNUSED(file);
  return Backend::None;
#endif
}

#ifdef Q_OS_MACOS
QString statusText(OSStatus status)
{
  // what the user did, not the Security framework's "The user name or passphrase you entered is not
  // correct" for an access that was denied
  if (status == errSecAuthFailed || status == errSecInteractionNotAllowed || status == errSecUserCanceled)
    return QString("access to the keychain item was not allowed (%1)").arg(status);
  QString text;
  if (CFStringRef msg = SecCopyErrorMessageString(status, nullptr))
  {
    char buf[512];
    if (CFStringGetCString(msg, buf, sizeof(buf), kCFStringEncodingUTF8)) text = QString::fromUtf8(buf);
    CFRelease(msg);
  }
  return text.isEmpty() ? QString("error %1").arg(status) : QString("%1 (%2)").arg(text).arg(status);
}

CFStringRef cfString(const QString & s)
{
  const QByteArray u = s.toUtf8();
  return CFStringCreateWithBytes(kCFAllocatorDefault, reinterpret_cast<const UInt8 *>(u.constData()), u.size(), kCFStringEncodingUTF8, false);
}

// The test keychain named by FREESCP_KEYCHAIN (the SecKeychain API is deprecated, but it is the
// only way to address a keychain file; the login keychain needs none of it).
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
SecKeychainRef openFile(const QString & path, QString * error)
{
  SecKeychainRef ref = nullptr;
  const OSStatus st = SecKeychainOpen(path.toUtf8().constData(), &ref);
  if (st != errSecSuccess) { if (error) *error = statusText(st); return nullptr; }
  return ref;
}
#pragma clang diagnostic pop

// Scripted runs never show the system's "unlock the keychain" / "allow access" dialogs: a locked
// keychain then answers errSecInteractionNotAllowed (the tests check that path this way).
void noUiWhenScripted()
{
  static bool done = false;
  if (done) return;
  done = true;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
  if (uiScripted()) SecKeychainSetUserInteractionAllowed(false);
#pragma clang diagnostic pop
}

// A query for `item`, with the test keychain added where needed. Caller releases.
CFMutableDictionaryRef query(const keychain::Item & item, bool forAdd, QString * error, bool * failed)
{
  *failed = false;
  noUiWhenScripted();
  CFMutableDictionaryRef q = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  CFDictionarySetValue(q, kSecClass, kSecClassGenericPassword);
  CFStringRef service = cfString(item.service), acct = cfString(item.account);
  CFDictionarySetValue(q, kSecAttrService, service);
  CFDictionarySetValue(q, kSecAttrAccount, acct);
  CFRelease(service); CFRelease(acct);
  QString file;
  if (backend(&file) == Backend::File)
  {
    SecKeychainRef kc = openFile(file, error);
    if (kc == nullptr) { *failed = true; return q; }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    if (forAdd) CFDictionarySetValue(q, kSecUseKeychain, kc);
    else
    {
      const void * items[] = { kc };
      CFArrayRef list = CFArrayCreate(kCFAllocatorDefault, items, 1, &kCFTypeArrayCallBacks);
      CFDictionarySetValue(q, kSecMatchSearchList, list);
      CFRelease(list);
    }
#pragma clang diagnostic pop
    CFRelease(kc);
  }
  return q;
}

void setShown(CFMutableDictionaryRef d, const keychain::Item & item)
{
  CFStringRef label = cfString(item.label), desc = cfString(item.description);
  CFDictionarySetValue(d, kSecAttrLabel, label);
  CFDictionarySetValue(d, kSecAttrDescription, desc);
  CFRelease(label); CFRelease(desc);
}
#endif

} // namespace

namespace keychain {

bool available() { return backend(nullptr) != Backend::None; }

QString describe()
{
  QString file;
  switch (backend(&file))
  {
    case Backend::Default: return "the macOS Keychain";
    case Backend::File: return "the keychain " + file;
    default: return QString();
  }
}

Result read(const Item & item, QByteArray & secret, QString * error)
{
  secret.clear();
#ifdef Q_OS_MACOS
  if (!available()) { if (error) *error = "No keychain is in use."; return Result::Failed; }
  bool failed = false;
  CFMutableDictionaryRef q = query(item, false, error, &failed);
  if (failed) { CFRelease(q); return Result::Failed; }
  CFDictionarySetValue(q, kSecReturnData, kCFBooleanTrue);
  CFDictionarySetValue(q, kSecMatchLimit, kSecMatchLimitOne);
  CFTypeRef data = nullptr;
  const OSStatus st = SecItemCopyMatching(q, &data);
  CFRelease(q);
  if (st == errSecItemNotFound) return Result::NotFound;
  if (st != errSecSuccess || data == nullptr) { if (error) *error = statusText(st); return Result::Failed; }
  CFDataRef d = static_cast<CFDataRef>(data);
  secret = QByteArray(reinterpret_cast<const char *>(CFDataGetBytePtr(d)), static_cast<int>(CFDataGetLength(d)));
  CFRelease(data);
  return Result::Found;
#else
  Q_UNUSED(item);
  if (error) *error = "No keychain is in use.";
  return Result::Failed;
#endif
}

bool write(const Item & item, const QByteArray & secret, QString * error)
{
#ifdef Q_OS_MACOS
  if (!available()) { if (error) *error = "No keychain is in use."; return false; }
  bool failed = false;
  CFDataRef data = CFDataCreate(kCFAllocatorDefault, reinterpret_cast<const UInt8 *>(secret.constData()), secret.size());
  // replace what is there
  CFMutableDictionaryRef match = query(item, false, error, &failed);
  OSStatus st = errSecItemNotFound;
  if (!failed)
  {
    CFMutableDictionaryRef change = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(change, kSecValueData, data);
    setShown(change, item);
    st = SecItemUpdate(match, change);
    CFRelease(change);
  }
  CFRelease(match);
  if (failed) { CFRelease(data); return false; }
  if (st == errSecItemNotFound)
  {
    CFMutableDictionaryRef add = query(item, true, error, &failed);
    if (!failed)
    {
      CFDictionarySetValue(add, kSecValueData, data);
      setShown(add, item);
      st = SecItemAdd(add, nullptr);
    }
    CFRelease(add);
    if (failed) { CFRelease(data); return false; }
  }
  CFRelease(data);
  if (st != errSecSuccess) { if (error) *error = statusText(st); return false; }
  return true;
#else
  Q_UNUSED(item); Q_UNUSED(secret);
  if (error) *error = "No keychain is in use.";
  return false;
#endif
}

bool remove(const Item & item, QString * error)
{
#ifdef Q_OS_MACOS
  if (!available()) return true;
  bool failed = false;
  CFMutableDictionaryRef q = query(item, false, error, &failed);
  if (failed) { CFRelease(q); return false; }
  const OSStatus st = SecItemDelete(q);
  CFRelease(q);
  if (st == errSecSuccess || st == errSecItemNotFound) return true;
  if (error) *error = statusText(st);
  return false;
#else
  Q_UNUSED(item); Q_UNUSED(error);
  return true;
#endif
}

} // namespace keychain
