//---------------------------------------------------------------------------
// localnetwork.h - macOS 15 and later: does the system let FreeSCP reach the local network?
//
// The first connection to a server on the local network makes macOS ask the user, but connect()
// does not wait for the answer: it fails at once, as if the server could not be reached. The probe
// asks the Network framework (Apple TN3179) whether that is the reason, and follows the answer. It
// opens a UDP path to the server and sends nothing on it.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_LOCALNETWORK_H
#define WINSCP_UIQT_LOCALNETWORK_H

#include <memory>
#include <string>

namespace localnetwork {

enum class Access { Unknown, Denied, Allowed };   // Denied: refused, or not answered yet

class Probe
{
public:
  Probe(const std::string & host, int port);
  ~Probe();
  Probe(const Probe &) = delete;
  Probe & operator =(const Probe &) = delete;
  Access access() const;
private:
  struct Impl;
  std::unique_ptr<Impl> FImpl;
};

// Whether this system has the permission at all
bool applies();

}

#endif
