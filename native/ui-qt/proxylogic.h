//---------------------------------------------------------------------------
// proxylogic.h - the proxy named by the system's settings or by an environment variable. No Qt and no engine needed.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_PROXYLOGIC_H
#define WINSCP_UIQT_PROXYLOGIC_H

#include <cctype>
#include <string>

namespace proxylogic {

struct HttpProxy
{
  std::string host; int port = 0;
  bool found() const { return !host.empty(); }
};

// "proxy:3128", "http://user:password@proxy:3128/", "http=proxy:3128;https=...", "[::1]:3128". Port 80 if there is none, as in WinSCP
// (Tools.cpp, AutodetectProxy). Not found: another kind than an HTTP proxy (socks5://, one that is itself spoken to over TLS), or
// not a proxy. A user name and password in it are not taken: nobody has said that they are to be stored.
inline HttpProxy parseHttpProxy(std::string text)
{
  HttpProxy r;
  auto trim = [](std::string & s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.erase(0, 1); };
  auto lower = [](std::string s) { for (char & c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; };
  trim(text);
  if (const size_t eq = text.find('='); eq != std::string::npos && text.find("://") > eq)         // one for each protocol: that of http
  {
    std::string rest = text, http;
    while (!rest.empty() && http.empty())
    {
      const size_t end = rest.find(';');
      std::string one = rest.substr(0, end); rest = end == std::string::npos ? std::string() : rest.substr(end + 1);
      trim(one);
      const size_t is = one.find('=');
      if (is == std::string::npos) http = one; else if (lower(one.substr(0, is)) == "http") http = one.substr(is + 1);
    }
    text = http; trim(text);
  }
  if (const size_t scheme = text.find("://"); scheme != std::string::npos)
  {
    if (lower(text.substr(0, scheme)) != "http") return r;
    text.erase(0, scheme + 3);
  }
  if (const size_t slash = text.find_first_of("/?#"); slash != std::string::npos) text.erase(slash);
  if (const size_t at = text.rfind('@'); at != std::string::npos) text.erase(0, at + 1);
  std::string host = text, port;
  if (!text.empty() && text[0] == '[')
  {
    const size_t end = text.find(']');
    if (end == std::string::npos) return r;
    host = text.substr(1, end - 1); port = text.substr(end + 1);
    if (!port.empty() && port[0] != ':') return r;
    if (!port.empty()) port.erase(0, 1);
  }
  else if (const size_t colon = text.rfind(':'); colon != std::string::npos && text.find(':') == colon) { host = text.substr(0, colon); port = text.substr(colon + 1); }
  for (const char c : host) if (static_cast<unsigned char>(c) <= ' ' || c == ';' || c == ',') return r;
  int number = 80;
  if (!port.empty())
  {
    if (port.size() > 5 || port.find_first_not_of("0123456789") != std::string::npos) return r;
    number = std::stoi(port);
    if (number < 1 || number > 65535) return r;
  }
  r.host = host; r.port = number;
  return r;
}

} // namespace proxylogic

#endif
