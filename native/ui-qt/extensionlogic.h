//---------------------------------------------------------------------------
// extensionlogic.h - WinSCP's extensions ("*.WinSCPextension*"): a script with lines like "@name ..." in the comments at its beginning.
// What TCustomCommandType::LoadExtension, ParseOption and GetCommandWithExpandedOptions (source/windows/WinConfiguration.cpp) do,
// without the interface and the engine (tests/logic_test.cpp).
//
// What differs: the command is run by a shell here. A value somebody has typed, or that comes from the server (the remote path as the
// default of a field), stays text: "$(...)" in it is not run (expand()). What the extension itself brings (its defaults
// and the values of its lists) is part of the script, and goes in as it is.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_EXTENSIONLOGIC_H
#define WINSCP_UIQT_EXTENSIONLOGIC_H

#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace extensionlogic
{
inline const char * const kSuffix = ".WinSCPextension";

inline std::string lower(std::string s) { for (char & c : s) if (c >= 'A' && c <= 'Z') c = (char)(c + 32); return s; }
inline std::string trim(const std::string & s)
{
  size_t a = 0, b = s.size();
  while (a < b && (unsigned char)s[a] <= ' ') ++a;
  while (b > a && (unsigned char)s[b - 1] <= ' ') --b;
  return s.substr(a, b - a);
}
inline bool starts(const std::string & s, const std::string & with) { return s.size() >= with.size() && lower(s.substr(0, with.size())) == lower(with); }

// "Name.WinSCPextension.sh" -> "Name"; "" = not the file of an extension
inline std::string idOf(const std::string & fileName)
{
  const std::string suffix = lower(kSuffix); const size_t p = lower(fileName).find(suffix), end = p + suffix.size();
  return p == std::string::npos || p == 0 || (end != fileName.size() && fileName[end] != '.') ? std::string() : fileName.substr(0, p);
}
// "a\"b c\" d" : the next word, WinSCP's CutTokenEx
inline bool cutToken(std::string & s, std::string & token)
{
  token.clear(); size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
  if (i == s.size()) { s.clear(); return false; }
  bool quoting = false;
  for (; i < s.size() && (quoting || (s[i] != ' ' && s[i] != '\t')); ++i)
    if (s[i] != '"') token += s[i];
    else if (quoting && i + 1 < s.size() && s[i + 1] == '"') { token += '"'; ++i; }
    else quoting = !quoting;
  s = i < s.size() ? s.substr(i + 1) : std::string();
  return true;
}

struct Option
{
  enum Kind { Unknown, Label, Link, Separator, Group, TextBox, File, DropDownList, ComboBox, CheckBox };
  enum Flag { Run = 1, Config = 2, Site = 4 };
  std::string id; unsigned flags = 0; Kind kind = Unknown;
  std::string caption, byDefault; std::vector<std::string> params;
  bool sessionLog = false;                 // "sessionlogfile": its caption (if it has none) and where it is are the application's to say
  bool pause = false;                      // "pausecheckbox": the same
  bool isControl() const { return id != "-"; }
  bool canHavePatterns() const { return kind == TextBox || kind == File; }
};
struct Extension
{
  std::string name, command, description, homePage, optionsPage, shortcut;
  bool local = true, directories = false, recursive = false, showResults = false, copyResults = false, remoteFiles = false, messageResults = false;
  std::vector<Option> options;
  std::vector<std::pair<std::string, std::string>> require;      // "winscp", "6.5"
  bool any(unsigned flag) const { return std::any_of(options.begin(), options.end(), [flag](const Option & o) { return (o.flags & flag) != 0; }); }
};
struct Problem { enum Kind { None, NotFound, BadValue, Missing } kind = None; std::string value, directive; };

inline bool parseOption(std::string value, Option & o)
{
  std::string word;
  if (!cutToken(value, o.id)) return false;
  o.flags = 0;
  while (cutToken(value, word) && !word.empty() && word[0] == '-')
  {
    word = lower(word);
    if (word == "-run") o.flags |= Option::Run; else if (word == "-config") o.flags |= Option::Config; else if (word == "-site") o.flags |= Option::Site; else return false;
  }
  if ((o.flags & (Option::Run | Option::Config)) == 0) o.flags |= Option::Config;
  word = lower(word);
  static const std::map<std::string, Option::Kind> kinds = { { "label", Option::Label }, { "link", Option::Link }, { "separator", Option::Separator }, { "group", Option::Group }, { "textbox", Option::TextBox },
    { "file", Option::File }, { "sessionlogfile", Option::File }, { "dropdownlist", Option::DropDownList }, { "combobox", Option::ComboBox }, { "checkbox", Option::CheckBox }, { "pausecheckbox", Option::CheckBox } };
  const auto k = kinds.find(word); o.kind = k == kinds.end() ? Option::Unknown : k->second;
  o.sessionLog = word == "sessionlogfile"; o.pause = word == "pausecheckbox";
  if (o.kind == Option::Unknown) return true;              // (of a later version)
  if (o.isControl() != (o.kind >= Option::TextBox)) return false;
  if (o.kind == Option::Separator) return true;
  if (!cutToken(value, o.caption) && !o.sessionLog && !o.pause) return false;
  if (cutToken(value, o.byDefault)) { while (cutToken(value, word)) o.params.push_back(word); }
  else if (o.pause) o.byDefault = "-pause";
  if (o.pause && o.params.empty()) o.params.push_back("-pause");
  return true;
}

inline bool optionAskedFirst(const Extension & e);
inline Problem parse(const std::string & text, Extension & e)
{
  e = Extension(); bool any = false, ended = false; std::string collected;
  const auto bad = [](const std::string & v, const std::string & d) { return Problem{ Problem::BadValue, v, d }; };
  size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0;
  while (!ended && at <= text.size())
  {
    const size_t nl = std::min(text.find('\n', at), text.size());
    std::string line = trim(text.substr(at, nl - at)); at = nl + 1;
    std::replace(line.begin(), line.end(), '\t', ' ');
    if (!line.empty())
    {
      // (a line that is no comment ends it; the one before, if it was to be continued, still counts)
      if (line[0] == '@') {}
      else if (starts(line, "rem ")) line = trim(line.substr(4));
      else if (line[0] == '#' || line[0] == ';' || line[0] == '\'') line = trim(line.substr(1));
      else if (starts(line, "//")) line = trim(line.substr(2));
      else { ended = true; line.clear(); }
    }
    const bool more = !line.empty() && line.back() == '^';
    if (more) line = trim(line.substr(0, line.size() - 1));
    if (!line.empty()) collected += (collected.empty() ? "" : " ") + line;
    if (more) continue;
    const size_t space = collected.find(' ');
    if (!collected.empty() && collected[0] == '@' && space != std::string::npos && space >= 2)
    {
      const std::string key = lower(collected.substr(1, space - 1)), directive = "@" + key, value = trim(collected.substr(space + 1));
      const std::string v = lower(value); bool known = true;
      if (key == "name") e.name = value;
      else if (key == "command") e.command = value;
      else if (key == "require") { std::string rest = value, what; cutToken(rest, what); e.require.emplace_back(lower(what), trim(rest)); }
      else if (key == "side") { if (v != "local" && v != "remote") return bad(value, directive); e.local = v == "local"; }
      else if (key == "flag")
      {
        if (v == "applytodirectories") e.directories = true; else if (v == "recursive") e.recursive = true; else if (v == "showresults") e.showResults = true;
        else if (v == "copyresults") e.copyResults = true; else if (v == "remotefiles") e.remoteFiles = true; else if (v == "showresultsinmsgbox") e.messageResults = true;
        else return bad(value, directive);
      }
      else if (key == "shortcut") e.shortcut = value;
      else if (key == "option") { Option o; if (!parseOption(value, o)) return bad(value, directive); e.options.push_back(o); }
      else if (key == "description") e.description = value;
      else if (key == "homepage") e.homePage = value;
      else if (key == "optionspage") e.optionsPage = value;
      else if (key != "author" && key != "version" && key != "source") known = false;
      any = any || known;
    }
    collected.clear();
  }
  if (!any) return Problem{ Problem::NotFound, "", "" };
  if (e.name.empty()) return Problem{ Problem::Missing, "", "@name" };
  if (e.command.empty()) return Problem{ Problem::Missing, "", "@command" };
  if (optionAskedFirst(e)) return bad(e.command, "@command");
  return Problem();
}

// "6.5.3" is enough for "6.5" : compared number by number
inline bool versionEnough(const std::string & have, const std::string & want)
{
  size_t a = 0, b = 0;
  const auto next = [](const std::string & s, size_t & i) { long n = 0; while (i < s.size() && std::isdigit((unsigned char)s[i])) n = std::min(n * 10 + (s[i++] - '0'), 99999999L); while (i < s.size() && !std::isdigit((unsigned char)s[i])) ++i; return n; };
  while (a < have.size() || b < want.size()) { const long x = next(have, a), y = next(want, b); if (x != y) return x > y; }
  return true;
}

// The value of a list's entry "value=Text shown", and its text
inline std::pair<std::string, std::string> entry(const std::string & param)
{ const size_t p = param.find('='); return p == std::string::npos || p == 0 ? std::make_pair(param, param) : std::make_pair(param.substr(0, p), param.substr(p + 1)); }

// Is this what the extension itself brings?
inline bool ownValue(const Option & o, const std::string & value)
{
  if (value.empty() || value == o.byDefault) return true;            // (nothing: a box that is not ticked)
  return std::any_of(o.params.begin(), o.params.end(), [&](const std::string & p) { return value == (o.kind == Option::CheckBox ? p : entry(p).first); });
}
inline std::string escapePatterns(const std::string & s) { std::string r; for (const char c : s) { r += c; if (c == '!') r += '!'; } return r; }
// `text` as one word of a shell, whatever is in it. (Of several lines one is made: a command for a server is a line.) There is no "!" in it: the
// engine reads those before the shell does, and takes even "!!" for the name of a file.
inline std::string quoted(const std::string & text)
{
  std::string r = "'";
  for (const char c : text) if (c == '\'') r += "'\\''"; else if (c == '!') r += std::string("'\"$(") + "printf" + " '\\041')\"'"; else if (c == '\n' || c == '\r') r += ' '; else if (c != '\0') r += c;
  return r + "'";
}

// Where in a command a place is: inside of '...', "...", $(...) or `...`, which can be in one another
class Place
{
public:
  void step(const std::string & s, size_t & i)            // goes on by what is at s[i], a character or two
  {
    const char c = s[i], top = FIn.empty() ? 0 : FIn.back();
    if (top == '\'') { if (c == '\'') FIn.pop_back(); ++i; return; }
    if (c == '\\' && i + 1 < s.size()) { i += 2; return; }
    if (c == '$' && i + 1 < s.size() && s[i + 1] == '(') { FIn += '('; i += 2; return; }
    if (c == '`' || c == '"') { if (top == c) FIn.pop_back(); else FIn += c; }
    else if (top != '"') { if (c == '\'' || c == '(') FIn += c; else if (c == ')' && top == '(') FIn.pop_back(); }
    ++i;
  }
  char quote() const { const char top = FIn.empty() ? 0 : FIn.back(); return top == '\'' || top == '"' ? top : 0; }
private:
  std::string FIn;
};
// The length of "!`command`" or "!?prompt?default!" (or "!?prompt!") at s[i], 0 if there is none. WinSCP runs or asks these before the command.
inline size_t askedFirst(const std::string & s, size_t i)
{
  if (s[i] != '!' || i + 1 >= s.size()) return 0;
  if (s[i + 1] == '`') { const size_t end = s.find('`', i + 2); return end == std::string::npos ? 0 : end + 1 - i; }
  if (s[i + 1] != '?') return 0;
  const size_t end = s.find('!', i + 2); return end == std::string::npos ? 0 : end + 1 - i;
}
// Is there an option at command[i]? `end`: its second "%"
inline const Option * optionAt(const Extension & e, size_t i, size_t & end)
{
  if (e.command[i] != '%' || (end = e.command.find('%', i + 1)) == std::string::npos) return nullptr;
  const std::string id = lower(e.command.substr(i + 1, end - i - 1));
  const auto o = std::find_if(e.options.begin(), e.options.end(), [&](const Option & x) { return x.isControl() && lower(x.id) == id; });
  return o == e.options.end() ? nullptr : &*o;
}
// An option in "!`...`" or "!?...!" would be read by others before a shell sees it: not possible here
inline bool optionAskedFirst(const Extension & e)
{
  for (size_t i = 0; i < e.command.size();)
  {
    if (e.command.compare(i, 2, "!!") == 0) { i += 2; continue; }
    const size_t n = askedFirst(e.command, i); size_t end;
    for (size_t k = i; k < i + n; ++k) if (optionAt(e, k, end) != nullptr) return true;
    i += n > 0 ? n : 1;
  }
  return false;
}

// The command with the values of its options ("%Id%") and its own path ("%EXTENSION_PATH%"). `stored`: false = no value is stored.
// A value that is not the extension's own is never part of the command: it is assigned to a variable before it, and the command names that. So
// wherever the place is, and however it was understood here, a shell takes the value for text.
// `foreign`: it is not the extension's own, whatever it looks like (the patterns in its default have been filled in).
struct Value { std::string text; bool foreign = false; };
inline std::string expand(const Extension & e, const std::string & path, const std::function<bool(const Option &, Value &)> & stored)
{
  std::string r, before; Place place; int n = 0;
  const auto variable = [&](const std::string & value, bool oneWord) {
    const std::string name = "FREESCP_OPTION_" + std::to_string(++n), ref = "${" + name + "}";
    before += name + "=" + quoted(value) + "; ";
    return place.quote() == '"' ? ref : place.quote() == '\'' ? "'\"" + ref + "\"'" : oneWord ? "\"" + ref + "\"" : ref; };
  const std::string own = "%EXTENSION_PATH%";
  for (size_t i = 0; i < e.command.size();)
  {
    if (e.command.compare(i, 2, "!!") == 0) { r += "!!"; i += 2; continue; }
    if (const size_t asked = askedFirst(e.command, i); asked > 0)
    {
      std::string s = e.command.substr(i, asked); i += asked;
      // (only a path with nothing in it that a shell or WinSCP would read; else it stays, and the command fails)
      const bool plain = std::none_of(path.begin(), path.end(), [](char c) { return std::string("$`\"'\\;&|<>()*?[]{}~#!\n%").find(c) != std::string::npos; });
      for (size_t p; plain && (p = s.find(own)) != std::string::npos;) s.replace(p, own.size(), path);
      r += s; continue;
    }
    if (e.command.compare(i, own.size(), own) == 0) { r += variable(path, true); i += own.size(); continue; }
    size_t end;
    if (const Option * o = optionAt(e, i, end); o != nullptr)
    {
      Value v; const bool has = stored(*o, v);
      if (!has) v.text = o->byDefault;
      if (!v.foreign && ownValue(*o, v.text)) r += has || !o->canHavePatterns() ? escapePatterns(v.text) : v.text;
      else r += variable(v.text, v.foreign);
      i = end + 1; continue;
    }
    const size_t from = i; place.step(e.command, i); r += e.command.substr(from, i - from);
  }
  return before + r;
}
// A default that is not filled in to be shown: a password is in it (!P, the address !S, and the key's !E), or it is asked or run first
inline bool keepsPatterns(const std::string & byDefault)
{
  for (size_t i = 0; i + 1 < byDefault.size(); ++i)
    if (byDefault[i] == '!') { if (std::string("pPsSeE?`").find(byDefault[i + 1]) != std::string::npos) return true; if (byDefault[i + 1] == '!') ++i; }
  return false;
}
// IsCustomShortCut: Ctrl and a number, or a letter with at least two of Shift, Ctrl and Alt ("Ctrl+Shift+A"), so that no key of the window is taken
inline bool shortcutAllowed(const std::string & portable)
{
  std::string s = lower(portable); int held = 0; bool ctrl = false;
  for (const char * m : { "ctrl+", "alt+", "shift+", "meta+" }) if (const size_t p = s.find(m); p != std::string::npos) { s.erase(p, std::string(m).size()); ++held; ctrl = ctrl || std::string(m) == "ctrl+"; }
  return s.size() == 1 && ((s[0] >= '0' && s[0] <= '9' && held == 1 && ctrl) || (s[0] >= 'a' && s[0] <= 'z' && held >= 2));
}
// Under which name a value is kept: per site, if the option says so
inline std::string optionKey(const std::string & id, const Option & o, const std::string & site)
{ return id + "/" + o.id + ((o.flags & Option::Site) ? "/" + site : std::string()); }
}

#endif
