//---------------------------------------------------------------------------
// scriptcode.h — "Generate Code" (WinSCP: GenerateUrl.cpp): the commands of a script as a script file, as arguments of the command line, or as a
// shell script - where WinSCP has batch files and PowerShell. Pure text: no Qt, no engine; unit-tested with the shell itself.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SCRIPTCODE_H
#define WINSCP_UIQT_SCRIPTCODE_H

#include <string>
#include <vector>

namespace scriptcode
{
enum Format { ScriptFile, CommandLine, ShellScript };

// A parameter of a script command: in quotes if it needs them, quotes in it doubled (WinSCP: QuoteStringParam)
inline std::string parameter(const std::string & s)
{
  if (!s.empty() && s.find_first_of(" \t\"") == std::string::npos && s[0] != '-' && s[0] != '#') return s;
  std::string r = "\"";
  for (char c : s) { r += c; if (c == '"') r += c; }
  return r + "\"";
}
// Can it be written into a script at all? A line break would begin another command, and file names come from the server.
inline bool writable(const std::string & s) { return s.find_first_of("\r\n") == std::string::npos && s.find('\0') == std::string::npos; }
// A file name that begins with "-" is a switch to the commands, also in quotes
inline std::string fileName(const std::string & s) { return !s.empty() && s[0] == '-' ? "./" + s : s; }
// A name for `get`, which takes masks: one that stands for itself (WinSCP: Session.EscapeFileMask)
inline std::string literalMask(const std::string & s)
{ std::string r; for (char c : s) if (c == '[' || c == '*' || c == '?' || c == '%') { r += '['; r += c; r += ']'; } else { r += c; if (c == '<' || c == '>') r += c; } return r; }
// An argument for a POSIX shell. Nothing has a meaning inside of single quotes, so a file name is never run.
inline std::string shellArgument(const std::string & s)
{
  std::string r = "'";
  for (char c : s) if (c == '\'') r += "'\\''"; else r += c;
  return r + "'";
}

// `commands`: one each; "" is an empty line, "# ..." a remark. `program`: this application. `how`: the sentence above its command line
inline std::string make(Format format, const std::vector<std::string> & commands, const std::string & program, const std::string & how)
{
  const std::string options = "-log=\"$HOME/freescp.log\" -ini=nul";
  const auto remark = [](const std::string & c) { return !c.empty() && c[0] == '#'; };
  std::string r;
  if (format == ScriptFile)
  {
    for (const std::string & c : commands) r += c + "\n";
    return r + "\n# " + how + "\n# " + shellArgument(program) + " " + options + " -script=script.txt\n";
  }
  if (format == CommandLine)
  {
    r = options + " -command";
    for (const std::string & c : commands) if (!c.empty()) r += " " + shellArgument(remark(c) ? c.substr(c.find_first_not_of("# ")) : c);
    return r;
  }
  r = "#!/bin/sh\n\n" + shellArgument(program) + " \\\n  " + options + " \\\n  -command";
  for (const std::string & c : commands) if (!c.empty()) r += " \\\n    " + shellArgument(remark(c) ? c.substr(c.find_first_not_of("# ")) : c);
  return r + "\n\nresult=$?\nif [ $result -eq 0 ]; then\n  echo \"Success\"\nelse\n  echo \"Error\"\nfi\n\nexit $result\n";
}
}
#endif
