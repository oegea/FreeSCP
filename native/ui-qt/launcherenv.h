//---------------------------------------------------------------------------
// launcherenv.h - the environment of the programs FreeSCP opens, when it runs as an AppImage.
//
// The AppImage's AppRun (native/scripts/package-linux.sh) points LD_LIBRARY_PATH, QT_PLUGIN_PATH
// and QT_QPA_PLATFORM_PLUGIN_PATH into the bundle and saves what they were as
// FREESCP_SAVED_<name> ("1:<value>", or "0:" when unset). Once FreeSCP has started - its own
// libraries loaded, Qt's plugin paths read - restore() puts them back, so that a terminal, an editor
// or the browser it opens loads its own libraries and Qt instead of the bundle's. Outside an
// AppImage nothing is saved and restore() changes nothing.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_LAUNCHERENV_H
#define WINSCP_UIQT_LAUNCHERENV_H

#include <cstdlib>
#include <cstring>
#include <string>

namespace launcherenv
{
inline const char * const kNames[] = { "LD_LIBRARY_PATH", "QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH" };

// Returns how many variables were restored.
inline int restore()
{
  int restored = 0;
  for (const char * name : kNames)
  {
    const std::string key = std::string("FREESCP_SAVED_") + name;
    const char * saved = std::getenv(key.c_str());
    if (saved == nullptr) continue;
    if (std::strncmp(saved, "1:", 2) == 0) setenv(name, saved + 2, 1);
    else unsetenv(name);
    unsetenv(key.c_str());
    restored++;
  }
  return restored;
}
}

#endif
