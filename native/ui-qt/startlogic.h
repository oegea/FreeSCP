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
enum Command { None, Synchronize, KeepUpToDate, Edit, Upload, Refresh };
struct Start
{
  std::string session;                  // a name or an address, "" = none
  Command command = None;
  std::vector<std::string> parameters;  // [local directory] [remote directory], or the file to edit, those to upload, or the directory to read again
  bool newInstance = false;
  bool defaults = false;                // -upload does not ask where to and how
};

// "-synchronize", "--synchronize" or, as in WinSCP, "/synchronize" -> "synchronize". "" if it is none of ours: what starts with "/" is a path then.
inline std::string switchName(const std::string & argument)
{
  const size_t start = argument.compare(0, 2, "--") == 0 ? 2 : !argument.empty() && (argument[0] == '-' || argument[0] == '/') ? 1 : 0;
  if (start == 0) return std::string();
  std::string name = argument.substr(start);
  for (char & c : name) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  if (name == "defaults=0") name = "defaults";                      // (WinSCP: -defaults=5 shows the dialog, and accepts it after 5 seconds; here it is only shown)
  for (const char * known : { "synchronize", "keepuptodate", "edit", "upload", "refresh", "defaults", "newinstance" }) if (name == known) return name;
  return std::string();
}

inline size_t most(Command c) { return c == Edit || c == Refresh ? 1 : c == Upload ? size_t(-1) : 2; }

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
      if (name == "defaults") { r.defaults = true; continue; }
      if (r.command != None) continue;  // (the first one counts)
      r.command = name == "synchronize" ? Synchronize : name == "keepuptodate" ? KeepUpToDate : name == "edit" ? Edit : name == "upload" ? Upload : Refresh;
      wanted = most(r.command);
    }
    // (every file is meant to be uploaded: one that begins with "-", too. It is said if there is none of that name, not left out)
    else if (r.command == Upload && wanted > 0) { if (!a.empty()) r.parameters.push_back(a); }
    else if (a.empty() || a[0] == '-') wanted = 0;                 // (the system's, or Qt's)
    else if (wanted > 0 && r.parameters.size() < most(r.command)) { r.parameters.push_back(a); wanted--; }
    else if (r.session.empty()) r.session = a;
  }
  if ((r.command == Edit || r.command == Upload) && r.parameters.empty()) r.command = None;
  return r;
}
}
#endif
