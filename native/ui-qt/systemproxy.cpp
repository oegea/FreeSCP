//---------------------------------------------------------------------------
// systemproxy.cpp - see systemproxy.h.
//---------------------------------------------------------------------------
#include "systemproxy.h"
#include "uicommon.h"
#include <QProcess>
#ifdef Q_OS_MACOS
#include <CoreFoundation/CoreFoundation.h>
#include <SystemConfiguration/SystemConfiguration.h>
#endif

namespace systemproxy {

namespace {
using proxylogic::HttpProxy;

#ifdef Q_OS_MACOS
HttpProxy fromSystem()
{
  HttpProxy r;
  const CFDictionaryRef all = SCDynamicStoreCopyProxies(nullptr);
  if (all == nullptr) return r;
  auto number = [all](CFStringRef key) {
    int v = 0; const void * n = CFDictionaryGetValue(all, key);
    if (n != nullptr && CFGetTypeID(n) == CFNumberGetTypeID()) CFNumberGetValue(static_cast<CFNumberRef>(n), kCFNumberIntType, &v);
    return v; };
  const struct { CFStringRef on, host, port; } kinds[] = {
    { kSCPropNetProxiesHTTPEnable, kSCPropNetProxiesHTTPProxy, kSCPropNetProxiesHTTPPort },
    { kSCPropNetProxiesHTTPSEnable, kSCPropNetProxiesHTTPSProxy, kSCPropNetProxiesHTTPSPort } };
  for (const auto & k : kinds)
  {
    const void * h = CFDictionaryGetValue(all, k.host);
    if (r.found() || number(k.on) == 0 || h == nullptr || CFGetTypeID(h) != CFStringGetTypeID()) continue;
    r.host = s8(QString::fromCFString(static_cast<CFStringRef>(h)).trimmed());
    r.port = number(k.port); if (r.port < 1 || r.port > 65535) r.port = 80;
  }
  CFRelease(all);
  return r;
}
#else
// 'proxy.example' -> proxy.example; "" if there is no GNOME
QString gnome(const char * schema, const char * key)
{
  QProcess p; p.start("gsettings", { "get", schema, key }, QIODevice::ReadOnly);
  if (!p.waitForFinished(2000)) { p.kill(); p.waitForFinished(500); return QString(); }
  if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) return QString();
  QString t = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
  if (t.size() >= 2 && t.startsWith('\'') && t.endsWith('\'')) t = t.mid(1, t.size() - 2);
  return t;
}

HttpProxy fromSystem()
{
  HttpProxy r;
  if (gnome("org.gnome.system.proxy", "mode") != "manual") return r;
  for (const char * schema : { "org.gnome.system.proxy.http", "org.gnome.system.proxy.https" })
  {
    const QString host = gnome(schema, "host").trimmed(); const int port = gnome(schema, "port").toInt();
    if (r.found() || host.isEmpty() || port < 1 || port > 65535) continue;
    r.host = s8(host); r.port = port;
  }
  return r;
}
#endif
} // namespace

HttpProxy detect()
{
  // (scripted runs must not depend on the settings of the computer they are on; FREESCP_SYSTEM_PROXY=system: they do)
  if (uiScripted() && qEnvironmentVariable("FREESCP_SYSTEM_PROXY") != "system")
    return proxylogic::parseHttpProxy(s8(qEnvironmentVariable("FREESCP_SYSTEM_PROXY")));
  HttpProxy r = fromSystem();
  for (const char * name : { "http_proxy", "HTTP_PROXY", "https_proxy", "HTTPS_PROXY", "all_proxy", "ALL_PROXY" })
    if (!r.found()) r = proxylogic::parseHttpProxy(s8(qEnvironmentVariable(name)));
  return r;
}

} // namespace systemproxy
