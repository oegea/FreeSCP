//---------------------------------------------------------------------------
// agentkeys.h - what an SSH agent answers when it is asked for its keys (no Qt, no engine), unit-tested in tests/logic_test.cpp.
// The answer comes from another program: every length in it is checked.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_AGENTKEYS_H
#define WINSCP_UIQT_AGENTKEYS_H

#include <cstdint>
#include <string>
#include <vector>

namespace agentkeys
{
struct Key { std::string algorithm, blob, comment; };       // blob: as in the second word of a .pub file, before Base64

// The string at `at` (its length, 4 bytes, before it), which goes behind it. False: it is longer than what is there.
inline bool text(const std::string & s, size_t & at, std::string & out)
{
  if (at > s.size() || s.size() - at < 4) return false;
  std::uint32_t n = 0; for (int i = 0; i < 4; ++i) n = (n << 8) | (unsigned char)s[at + (size_t)i];
  if (s.size() - at - 4 < n) return false;
  out = s.substr(at + 4, n); at += 4 + (size_t)n;
  return true;
}

// `reply`: SSH2_AGENT_IDENTITIES_ANSWER with its length before it. False: it is something else (an agent that is locked or refuses, no agent).
// Certificates are left out: the agent has the key itself, too, and that is what a site is given.
inline bool parse(const std::string & reply, std::vector<Key> & keys)
{
  keys.clear();
  size_t at = 0; std::string body;
  if (!text(reply, at, body) || body.size() < 5 || body[0] != 12) return false;
  std::uint32_t count = 0; for (size_t i = 1; i < 5; ++i) count = (count << 8) | (unsigned char)body[i];
  at = 5;
  for (std::uint32_t i = 0; i < count; ++i)
  {
    Key k; size_t in = 0;
    if (!text(body, at, k.blob) || !text(body, at, k.comment)) { keys.clear(); return false; }
    if (!text(k.blob, in, k.algorithm) || k.algorithm.empty() || k.algorithm.size() > 100) continue;
    bool plain = true; for (char c : k.algorithm) plain = plain && c > ' ' && c < 0x7F;
    if (!plain || k.algorithm.find("-cert-") != std::string::npos) continue;
    for (char & c : k.comment) if ((unsigned char)c < 0x20 || c == 0x7F) c = ' ';
    keys.push_back(k);
  }
  return true;
}

// The name of the file its public part is kept in: from the comment (a path, for some agents: its last part), and `mark`, which makes it one of its own
inline std::string fileName(const Key & key, const std::string & mark)
{
  std::string name;
  for (char c : key.comment.substr(key.comment.find_last_of('/') + 1))         // (npos + 1 = 0)
    name += (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || c == '_' || c == '@' || c == '.' ? c : '_';
  while (!name.empty() && (name[0] == '.' || name[0] == '-')) name.erase(0, 1);
  if (name.size() > 60) name.resize(60);
  return (name.empty() ? "key" : name) + "-" + mark + ".pub";
}
}

#endif
