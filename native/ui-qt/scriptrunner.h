//---------------------------------------------------------------------------
// scriptrunner.h — WinSCP's scripting (winscp.com): commands from a file, from the command line or typed, without a window. The language is
// WinSCP's own (source/core/Script.cpp), and so is what asks, waits and decides about errors (source/windows/ConsoleRunner.cpp).
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SCRIPTRUNNER_H
#define WINSCP_UIQT_SCRIPTRUNNER_H
#include <functional>
#include <string>
#include <vector>
#include "enginebridge.h"

namespace scriptrunner
{
struct Host
{
  std::string version, program;                     // FreeSCP's, and how the user has called it
  std::vector<std::string> sites;                   // names of the saved sites
  // `secrets`: with the passwords, too (that may ask for the master password)
  std::function<bool(const std::string & name, bool secrets, engine::ConnectOptions & o)> site;
  // Preferences > Transfer, "Default". Asked for only when a script is going to run with the settings of the interface
  std::function<engine::TransferSettings()> transfer;
  // Stores what differs between the two in that site. 0: nothing does, 1: done, -1: it could not be written, -2: refused, see SiteUpdate::WouldMix
  std::function<int(const std::string & name, const engine::ConnectOptions & before, const engine::ConnectOptions & after)> change;
};
// Is this a call for the console: /script, /command, /console, /help, /info, /copyid, /batchsettings...? (With "-" or "/", as WinSCP.)
bool wanted(const std::vector<std::string> & arguments);
// The exit code: 0, or 1 if anything went wrong
int run(const std::vector<std::string> & arguments, const Host & host);
// A line typed at the terminal without showing it, for the master password. False: there is no terminal, or the user gave up
bool askHidden(const std::string & prompt, std::string & answer);
}
#endif
