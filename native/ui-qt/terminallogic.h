//---------------------------------------------------------------------------
// terminallogic.h — the ssh command of Commands > Open Terminal (no Qt, no engine), unit-tested in
// tests/logic_test.cpp. Everything in it comes from the site, and a site may come from someone else
// (imported, shared): nothing in it may become an ssh option or a shell command.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_TERMINALLOGIC_H
#define WINSCP_UIQT_TERMINALLOGIC_H

#include <string>

namespace terminallogic {

struct SshTarget
{
  std::string host, user; int port = 22;
  std::string key;                              // OpenSSH private key (or .pub) for -i; empty = none
  bool tunnel = false;                          // through a jump host
  std::string tunnelHost, tunnelUser; int tunnelPort = 22;
  std::string tunnelKey;                        // the jump host's key; empty = none (then -J)
  bool agentForward = false;
  int ipVersion = 0;                            // 4 or 6: only that one (to the jump host, if there is one)
  bool compression = false;
  bool gssapi = false, gssapiDelegate = false;  // Kerberos: log in with the ticket; hand it to the server
  std::string proxyCommand;                     // the site's local proxy command, patterns filled in (not with a jump host)
};

// Single-quoted for bash / sh.
inline std::string shellQuote(const std::string & v)
{
  std::string r = "'";
  for (char c : v) { if (c == '\'') r += "'\\''"; else r += c; }
  return r + "'";
}

// A host or user name that can go to ssh as it is: not empty, no leading '-' (an option), and only
// letters, digits (any non-ASCII UTF-8 too), '.', '-', '_'; hosts also ':' and '[]' (IPv6),
// users also '+', '@' and '\' (user@domain, DOMAIN\user).
inline bool safeName(const std::string & v, bool host)
{
  if (v.empty() || v[0] == '-') return false;
  for (unsigned char c : v)
  {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0x80) continue;
    if (c == '.' || c == '-' || c == '_') continue;
    if (host && (c == ':' || c == '[' || c == ']')) continue;
    if (!host && (c == '+' || c == '@' || c == '\\')) continue;
    return false;
  }
  return true;
}

// The command line (for bash). Empty when a name is not safe, or a key path has a '%' (ssh would
// expand it, and checks the file before expanding: such a path is given as a link, see
// engine::terminalKeyFile).
inline std::string sshCommand(const SshTarget & t)
{
  if (t.key.find('%') != std::string::npos || t.tunnelKey.find('%') != std::string::npos) return std::string();
  const bool tunnel = t.tunnel && !t.tunnelHost.empty();
  if (!safeName(t.host, true) || !safeName(t.user, false)) return std::string();
  if (tunnel && (!safeName(t.tunnelHost, true) || (!t.tunnelUser.empty() && !safeName(t.tunnelUser, false))))
    return std::string();
  const std::string family = (t.ipVersion == 4) ? " -4" : (t.ipVersion == 6) ? " -6" : "";
  std::string cmd = "ssh";
  if (!tunnel) cmd += family;
  if (t.compression) cmd += " -C";
  if (!t.key.empty()) cmd += " -i " + shellQuote(t.key) + " -o IdentitiesOnly=yes";
  if (tunnel)
  {
    const std::string jump = (t.tunnelUser.empty() ? std::string() : t.tunnelUser + "@") + t.tunnelHost;
    if (t.tunnelKey.empty() && family.empty())
      cmd += " -J " + shellQuote(jump + ":" + std::to_string(t.tunnelPort));
    else   // -J cannot carry the jump host's key or the protocol version: a ProxyCommand (run by sh -c)
      cmd += " -o " + shellQuote("ProxyCommand=ssh" + family + (t.tunnelKey.empty() ? std::string() : " -i " + shellQuote(t.tunnelKey) + " -o IdentitiesOnly=yes")
                                 + " -p " + std::to_string(t.tunnelPort)
                                 + " -W %h:%p -- " + shellQuote(jump));
  }
  else if (!t.proxyCommand.empty())
  {
    std::string escaped;                       // ssh has %-patterns of its own
    for (char c : t.proxyCommand) { escaped += c; if (c == '%') escaped += c; }
    cmd += " -o " + shellQuote("ProxyCommand=" + escaped);
  }
  if (t.agentForward) cmd += " -o ForwardAgent=yes";
  if (t.gssapi) cmd += " -o GSSAPIAuthentication=yes";
  if (t.gssapi && t.gssapiDelegate) cmd += " -o GSSAPIDelegateCredentials=yes";
  cmd += " -p " + std::to_string(t.port) + " -- " + shellQuote(t.user + "@" + t.host);
  return cmd;
}

} // namespace terminallogic

#endif
