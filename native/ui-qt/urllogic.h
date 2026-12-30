//---------------------------------------------------------------------------
// urllogic.h — session URLs that come from outside: a link in a web page, a mail, another program. No Qt, no engine
// (unit-tested). Whoever wrote the URL is not trusted: here it is only decided whether it is looked at at all.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_URLLOGIC_H
#define WINSCP_UIQT_URLLOGIC_H

#include <cstdint>
#include <string>

#include "textmark.h"
#include <vector>

namespace urllogic {

// The protocols, as in the bundle's Info.plist and the .desktop file (checked by the section "urls" of e2e-features.sh). WinSCP registers
// ssh too, for which it opens PuTTY; http and https only with its prefix.
inline const std::vector<std::string> & schemes()
{
  static const std::vector<std::string> all = [] {
    std::vector<std::string> r = { "sftp", "scp", "ftp", "ftps", "ftpes", "dav", "davs", "s3" };
    for (size_t i = 0, n = r.size(); i < n; i++) r.push_back("winscp-" + r[i]);
    r.push_back("winscp-http"); r.push_back("winscp-https");
    return r;
  }();
  return all;
}

// Does it begin with one of them and "://"?
inline bool isSessionUrl(const std::string & url)
{
  const size_t colon = url.find("://");
  if (colon == std::string::npos || colon > 20) return false;
  std::string scheme = url.substr(0, colon);
  for (char & c : scheme) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  for (const std::string & s : schemes()) if (s == scheme) return true;
  return false;
}

// Without what stands behind the user name ("user:password;x-name=value;fingerprint=...@"): these are settings, WinSCP takes even the host
// from them ("sftp://user;x-hostname=evil@bank/"), and no check above has seen it.
inline std::string withoutSettings(const std::string & url)
{
  const size_t start = url.find("://");
  if (start == std::string::npos) return url;
  const size_t from = start + 3, end = url.find('/', from), at = url.rfind('@', end == std::string::npos ? std::string::npos : end);
  if (at == std::string::npos || at < from) return url;
  const size_t semicolon = url.find(';', from);
  return semicolon < at ? url.substr(0, semicolon) + url.substr(at) : url;
}

inline std::string decoded(const std::string & s)
{
  auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
  std::string r;
  for (size_t i = 0; i < s.size(); i++)
    if (s[i] == '%' && i + 2 < s.size() && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0) { r += (char)(hex(s[i + 1]) * 16 + hex(s[i + 2])); i += 2; }
    else r += s[i];
  return r;
}

// Control characters, what is not UTF-8, and (`name`) what is not seen or turns the text around: a host or user name must be what it looks like.
inline bool harmlessText(const std::string & s, bool name)
{
  for (size_t i = 0; i < s.size(); )
  {
    const unsigned char c = (unsigned char)s[i];
    const int more = c < 0x80 ? 0 : (c >= 0xC2 && c <= 0xDF) ? 1 : (c >= 0xE0 && c <= 0xEF) ? 2 : (c >= 0xF0 && c <= 0xF4) ? 3 : -1;
    if (more < 0 || i + (size_t)more >= s.size() + (more == 0 ? 1 : 0)) return false;
    std::uint32_t u = more == 0 ? c : c & (0x3F >> more);
    for (int k = 1; k <= more; k++) { const unsigned char n = (unsigned char)s[i + k]; if ((n & 0xC0) != 0x80) return false; u = (u << 6) | (n & 0x3F); }
    if ((more == 2 && u < 0x800) || (more == 3 && u < 0x10000) || u > 0x10FFFF || (u >= 0xD800 && u <= 0xDFFF)) return false;
    if (u < 0x20 || (u >= 0x7F && u <= 0x9F) || u == 0x2028 || u == 0x2029) return false;
    if (name && (u == 0xAD || u == 0x61C || u == 0x180E || (u >= 0x200B && u <= 0x200F) || (u >= 0x202A && u <= 0x202E) || (u >= 0x2060 && u <= 0x206F) || u == 0xFEFF ||
                 u == 0x3164 || u == 0xFFFC || u == 0xFFFD || (u >= 0xE0000 && u <= 0xE0FFF))) return false;
    i += (size_t)more + 1;
  }
  return true;
}

const size_t kMaxUrl = 8192, kMaxHost = 255, kMaxUser = 1024;

// Why this URL is not opened, "" = it may be shown to the user. `pasted`: by the user, who may also paste a https:// address of a WebDAV server
inline std::string problem(const std::string & url, bool pasted = false)
{
  if (url.size() > kMaxUrl) return TN("The address is too long.");
  if (pasted ? url.find("://") == std::string::npos : !isSessionUrl(url)) return TN("The address is not one of a protocol that FreeSCP can open.");
  const std::string rest = url.substr(url.find("://") + 3);
  const std::string authority = rest.substr(0, rest.find('/'));
  const size_t at = authority.rfind('@');
  const std::string host = decoded(at == std::string::npos ? authority : authority.substr(at + 1)), user = at == std::string::npos ? std::string() : decoded(authority.substr(0, at));
  if (!harmlessText(host, true) || !harmlessText(user, true) || !harmlessText(decoded(rest), false)) return TN("The address contains characters that cannot be displayed.");
  if (host.empty() || host[0] == ':') return TN("The address does not name a host.");
  if (host.size() > kMaxHost || user.size() > kMaxUser) return TN("The address is too long.");
  for (char c : host) if (c == ' ' || c == '/' || c == '\\' || c == '"' || c == '\'' || c == '<' || c == '>' || c == '`' || c == '$' || c == ';' || c == '|' || c == '&') return TN("The address does not name a valid host.");
  if (host[0] == '-') return TN("The address does not name a valid host.");
  return std::string();
}

// The argument of the command line that is a URL, "" if there is none
inline std::string fromArguments(const std::vector<std::string> & arguments)
{ for (const std::string & a : arguments) if (isSessionUrl(a)) return a; return std::string(); }

// A program as the Exec key of a .desktop file takes it (Desktop Entry Specification): in quotes, "%" doubled, and the backslashes once
// more because the value of the key is a string itself.
inline std::string desktopExec(const std::string & program)
{
  std::string r = "\"";
  for (char c : program)
    if (c == '"' || c == '`' || c == '$') { r += "\\\\"; r += c; }
    else if (c == '\\') r += "\\\\\\\\";
    else if (c == '%') r += "%%";
    else r += c;
  return r + "\"";
}
inline std::string desktopMimeTypes()
{ std::string r; for (const std::string & s : schemes()) r += "x-scheme-handler/" + s + ";"; return r; }

} // namespace urllogic

#endif
