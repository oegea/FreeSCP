//---------------------------------------------------------------------------
// sitelogic.h — names of saved sites and their folders (no Qt, no engine: unit-tested).
//
// As in WinSCP a site in a folder is called "Folder/Subfolder/Site", and a folder exists as long as
// there is a site in it. In the settings '/' would nest groups, so it is stored as "%2F" (the key also
// names the keychain items, see secrets.h).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SITELOGIC_H
#define WINSCP_UIQT_SITELOGIC_H

#include <functional>
#include <string>

namespace sitelogic {

inline std::string key(const std::string & name)
{
  std::string r;
  for (char c : name) if (c == '/') r += "%2F"; else r += c;
  return r;
}
inline std::string nameOf(const std::string & key)
{
  std::string r;
  for (size_t i = 0; i < key.size(); i++)
    if (key.compare(i, 3, "%2F") == 0) { r += '/'; i += 2; } else r += key[i];
  return r;
}
inline std::string folderOf(const std::string & name) { const size_t p = name.rfind('/'); return (p == std::string::npos) ? std::string() : name.substr(0, p); }
inline std::string baseName(const std::string & name) { const size_t p = name.rfind('/'); return (p == std::string::npos) ? name : name.substr(p + 1); }
inline std::string join(const std::string & folder, const std::string & name) { return folder.empty() ? name : folder + "/" + name; }
// Is `name` (a site or a folder) somewhere below `folder`? The empty folder holds everything.
inline bool isIn(const std::string & name, const std::string & folder)
{ return folder.empty() || (name.size() > folder.size() && name.compare(0, folder.size(), folder) == 0 && name[folder.size()] == '/'); }
// `name`, which is below folder `from`, when that folder becomes `to`.
inline std::string moved(const std::string & name, const std::string & from, const std::string & to)
{ return join(to, from.empty() ? name : name.substr(from.size() + 1)); }
// Without blanks around the parts and without empty parts ("/a//b /" -> "a/b").
inline std::string clean(const std::string & path)
{
  std::string r, part;
  auto add = [&] {
    const size_t a = part.find_first_not_of(" \t"), b = part.find_last_not_of(" \t");
    if (a != std::string::npos) r = join(r, part.substr(a, b - a + 1));
    part.clear();
  };
  for (char c : path) if (c == '/') add(); else part += c;
  add();
  return r;
}
// "Name", or "Name (1)", "Name (2)"... while it is taken (WinSCP's TNamedObjectList::MakeUniqueIn).
inline std::string unique(const std::string & name, const std::function<bool(const std::string &)> & taken)
{
  std::string r = name;
  for (int i = 1; taken(r); i++) r = name + " (" + std::to_string(i) + ")";
  return r;
}

} // namespace sitelogic

#endif
