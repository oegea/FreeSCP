// sessionurl_mac.mm — see sessionurl.h: the default application for a protocol
#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#include <QString>
#include <QStringList>

#include "translate.h"

bool macMakeDefaultUrlHandler(const QStringList & schemes, QString * error)
{
  NSString * const bundle = NSBundle.mainBundle.bundleIdentifier;
  if (bundle == nil) { if (error) *error = T("FreeSCP does not run from its application bundle."); return false; }
  QStringList failed;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"     // (what replaces it needs macOS 12)
  for (const QString & s : schemes)
    if (LSSetDefaultHandlerForURLScheme((__bridge CFStringRef)s.toNSString(), (__bridge CFStringRef)bundle) != noErr) failed << s;
#pragma clang diagnostic pop
  if (!failed.isEmpty() && error) *error = T("macOS did not accept it for: %1", failed.join(", "));
  return failed.isEmpty();
}
