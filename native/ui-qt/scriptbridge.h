//---------------------------------------------------------------------------
// scriptbridge.h — what scriptrunner.cpp needs from enginebridge.cpp. Engine types: only for files compiled with the engine's flags.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SCRIPTBRIDGE_H
#define WINSCP_UIQT_SCRIPTBRIDGE_H
#include <string>
#include <vector>
#include "enginebridge.h"

namespace scriptbridge
{
void init();                 // the engine, as for the interface: the same known hosts
// A session's settings as the interface makes them. `temps`: files to be deleted after the session.
void configure(TSessionData * d, const engine::ConnectOptions & o, std::vector<std::string> & temps);
// A site's settings as they are stored, also those that are switched off, and back. Not for a login; its secrets are left out.
void stored(TSessionData * d, engine::ConnectOptions o, std::vector<std::string> & temps);
engine::ConnectOptions options(TSessionData * d);
// Settings of Preferences > Transfer, for both directions
void transfer(TCopyParamType & cp, const engine::TransferSettings & settings);
// A private key PuTTY's code can read, see PrepareKey
UnicodeString prepareKey(const std::string & file, UnicodeString & passphrase, std::vector<std::string> & temps);
void removeKeys(std::vector<std::string> & temps);
std::string text(const char * english);
std::string explain(Exception & E);
}
#endif
