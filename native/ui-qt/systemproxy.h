//---------------------------------------------------------------------------
// systemproxy.h - "Autodetect" of the page Proxy: the HTTP proxy that the user has set for the whole system. WinSCP takes Windows' (Tools.cpp,
// AutodetectProxy). It only fills in the form: what is connected through is what the user then sees there and accepts.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SYSTEMPROXY_H
#define WINSCP_UIQT_SYSTEMPROXY_H

#include "proxylogic.h"

namespace systemproxy {
// macOS: System Settings > Network > Proxies (web proxy, else secure web proxy). Linux: GNOME's settings. Then http_proxy, https_proxy, all_proxy.
// As WinSCP does, configuration scripts (PAC, WPAD) are not evaluated: that would load a program from the network and run it.
proxylogic::HttpProxy detect();
}

#endif
