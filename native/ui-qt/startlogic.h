//---------------------------------------------------------------------------
// startlogic.h — the command line of the window, as WinSCP's (WinMain.cpp): a saved site, a folder of them, a workspace or an address, and what to do
// with it. Scripting has its own (scriptrunner.h). Pure: no Qt, no engine; unit-tested.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_STARTLOGIC_H
#define WINSCP_UIQT_STARTLOGIC_H

#include <string>
#include <vector>

namespace startlogic
{
enum Command { None, Synchronize, KeepUpToDate, Edit };
struct Start
{
  std::string session;                  // a name or an address, "" = none
  Command command = None;
  std::vector<std::string> parameters;  // [local directory] [remote directory], or the file to edit
  bool newInstance = false;
};

// "-synchronize", "--synchronize" or, as in WinSCP, "/synchronize" -> "synchronize". "" if it is none of ours: what starts with "/" is a path then.
inline std::string switchName(const std::string & argument)
{
  const size_t start = argument.compare(0, 2, "--") == 0 ? 2 : !argument.empty() && (argument[0] == '-' || argument[0] == '/') ? 1 : 0;
  if (start == 0) return std::string();
  std::string name = argument.substr(start);
  for (char & c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  for (const char * known : { "synchronize", "keepuptodate", "edit", "newinstance" }) if (name == known) return name;
  return std::string();
}

// `arguments` without the name of the program
inline Start parse(const std::vector<std::string> & arguments)
{
  Start r;
  bool skip = false;                    // the value of one of macOS's own ("-AppleLanguages (es)", "-NSDocumentRevisionsDebugMode YES")
  size_t wanted = 0;                    // how many more the last switch may take
  for (const std::string & a : arguments)
  {
    if (skip) { skip = false; continue; }
    if (a.compare(0, 3, "-NS") == 0 || a.compare(0, 6, "-Apple") == 0) { skip = true; continue; }
    const std::string name = switchName(a);
    if (!name.empty())
    {
      wanted = 0;
      if (name == "newinstance") { r.newInstance = true; continue; }
      if (r.command != None) continue;  // (the first one counts)
      r.command = name == "synchronize" ? Synchronize : name == "keepuptodate" ? KeepUpToDate : Edit;
      wanted = r.command == Edit ? 1 : 2;
    }
    else if (a.empty() || a[0] == '-') wanted = 0;                 // (the system's, or Qt's)
    else if (wanted > 0 && r.parameters.size() < (r.command == Edit ? 1u : 2u)) { r.parameters.push_back(a); wanted--; }
    else if (r.session.empty()) r.session = a;
  }
  if (r.command == Edit && r.parameters.empty()) r.command = None;
  return r;
}
}
#endif
