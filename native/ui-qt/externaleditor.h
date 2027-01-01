//---------------------------------------------------------------------------
// externaleditor.h - WinSCP's editor list (Preferences > Editors): which editor F4 opens a file in.
//
// The list is searched from the top; the first editor whose mask matches the file name is used, as
// in WinSCP (TEditorList::Find). An editor is the internal one, an external program (a command
// line; WinSCP's "!.!" stands for the file and is appended when missing), or the application the
// system associates with the file. On macOS an application bundle ("/Applications/BBEdit.app") is
// started with `open -a`, so the file opens in the running application. No Qt here: tested by
// tests/logic_test.cpp.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_EXTERNALEDITOR_H
#define WINSCP_UIQT_EXTERNALEDITOR_H

#include <cctype>
#include <string>
#include <vector>

#include "textmark.h"

namespace exteditor
{
enum Kind { Internal = 0, External = 1, Associated = 2 };

struct Editor
{
  int kind = Internal;
  std::string command;          // External only
  std::string mask = "*.*";
  bool text = false;            // External only: remote files are transferred as text (line endings converted)
};

inline std::vector<Editor> defaults() { return { Editor() }; }

// case-insensitive glob: '*' any run, '?' one character
inline bool glob(const char * p, const char * s)
{
  const char * star = nullptr, * resume = nullptr;
  while (*s)
  {
    if ((*p == '?') || ((*p != '*') && (std::tolower((unsigned char)*p) == std::tolower((unsigned char)*s)))) { p++; s++; }
    else if (*p == '*') { star = p++; resume = s; }
    else if (star) { p = star + 1; s = ++resume; }
    else return false;
  }
  while (*p == '*') p++;
  return *p == '\0';
}

// "*.txt; *.html, README" - any of them; "*.*" matches every file, also one without an extension
// (as WinSCP's file masks do). An empty mask matches nothing.
inline bool maskMatches(const std::string & masks, const std::string & name)
{
  size_t start = 0;
  while (start <= masks.size())
  {
    size_t end = masks.find_first_of(";,", start);
    if (end == std::string::npos) end = masks.size();
    std::string m = masks.substr(start, end - start);
    while (!m.empty() && std::isspace((unsigned char)m.front())) m.erase(0, 1);
    while (!m.empty() && std::isspace((unsigned char)m.back())) m.pop_back();
    if (!m.empty() && ((m == "*.*") || (m == "*") || glob(m.c_str(), name.c_str()))) return true;
    start = end + 1;
  }
  return false;
}

inline const Editor * forFile(const std::vector<Editor> & list, const std::string & name)
{
  for (const Editor & e : list) if (maskMatches(e.mask, name)) return &e;
  return nullptr;
}

// A command line into words: blanks separate, "double quotes" group (a quote inside is written \").
inline std::vector<std::string> splitCommand(const std::string & cmd)
{
  std::vector<std::string> words;
  std::string cur; bool inQuotes = false, have = false;
  for (size_t i = 0; i < cmd.size(); i++)
  {
    const char c = cmd[i];
    if ((c == '\\') && inQuotes && (i + 1 < cmd.size()) && ((cmd[i + 1] == '"') || (cmd[i + 1] == '\\'))) { cur += cmd[++i]; continue; }
    if (c == '"') { inQuotes = !inQuotes; have = true; continue; }
    if (!inQuotes && std::isspace((unsigned char)c)) { if (have) { words.push_back(cur); cur.clear(); have = false; } continue; }
    cur += c; have = true;
  }
  if (have) words.push_back(cur);
  return words;
}

// A path as it is typed in the command field: quoted when it has blanks or quotes.
inline std::string quoteIfNeeded(const std::string & path)
{
  if (path.find_first_of(" \t\"") == std::string::npos) return path;
  std::string q = "\"";
  for (char c : path) { if ((c == '"') || (c == '\\')) q += '\\'; q += c; }
  return q + "\"";
}

// What to run to open <file> with an external editor's command. False (with a reason) when the
// command is empty.
inline bool commandFor(const std::string & command, const std::string & file, bool mac,
                       std::string & program, std::vector<std::string> & args, std::string * error = nullptr)
{
  std::vector<std::string> words = splitCommand(command);
  if (words.empty()) { if (error) *error = TN("No editor command is set."); return false; }
  bool placed = false;
  for (size_t i = 1; i < words.size(); i++)
  {
    const size_t at = words[i].find("!.!");
    if (at != std::string::npos) { words[i].replace(at, 3, file); placed = true; }
  }
  if (!placed) words.push_back(file);
  std::string first = words[0];
  while ((first.size() > 1) && (first.back() == '/')) first.pop_back();
  const bool bundle = mac && (first.size() > 4) && (first.compare(first.size() - 4, 4, ".app") == 0);
  args.clear();
  if (bundle)
  {
    program = "open";
    args.push_back("-a"); args.push_back(first);
    for (size_t i = 1; i < words.size(); i++) args.push_back(words[i]);
  }
  else
  {
    program = words[0];
    for (size_t i = 1; i < words.size(); i++) args.push_back(words[i]);
  }
  return true;
}

// How an editor is shown in the list ("Internal editor", the command, "Associated application").
inline std::string describe(const Editor & e)
{
  if (e.kind == Internal) return TN("Internal editor");
  if (e.kind == Associated) return TN("Associated application");
  return e.command;
}
}

#endif
