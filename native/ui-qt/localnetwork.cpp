//---------------------------------------------------------------------------
// localnetwork.cpp - see localnetwork.h.
//---------------------------------------------------------------------------
#include "localnetwork.h"
#include "uicommon.h"
#include <QElapsedTimer>
#include <atomic>
#ifdef Q_OS_MACOS
#include <Network/Network.h>
#include <dispatch/dispatch.h>
#endif

namespace localnetwork {

namespace {
// Scripted runs cannot answer the system's question. FREESCP_LOCALNET=<ms>: denied, then allowed
// after that long; "denied": never allowed.
QString scripted() { return uiScripted() ? qEnvironmentVariable("FREESCP_LOCALNET") : QString(); }
}

struct Probe::Impl
{
  QElapsedTimer clock;
#ifdef Q_OS_MACOS
  // shared with the handlers, which may still be running when the probe is gone
  std::shared_ptr<std::atomic<Access>> state = std::make_shared<std::atomic<Access>>(Access::Unknown);
  nw_connection_t connection = nullptr;
#endif
};

#ifdef Q_OS_MACOS

bool applies()
{
  if (!scripted().isEmpty()) return true;
  if (__builtin_available(macOS 15.0, *)) return true;
  return false;
}

Probe::Probe(const std::string & host, int port) : FImpl(new Impl)
{
  FImpl->clock.start();
  if (!scripted().isEmpty() || !applies()) return;
  nw_endpoint_t endpoint = nw_endpoint_create_host(host.c_str(), std::to_string(port).c_str());
  nw_parameters_t parameters = nw_parameters_create_secure_udp(NW_PARAMETERS_DISABLE_PROTOCOL, NW_PARAMETERS_DEFAULT_CONFIGURATION);
  nw_connection_t connection = nw_connection_create(endpoint, parameters);
  nw_release(endpoint);
  nw_release(parameters);
  if (connection == nullptr) return;
  FImpl->connection = connection;
  auto state = FImpl->state;
  nw_connection_set_queue(connection, dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0));
  nw_connection_set_path_changed_handler(connection, ^(nw_path_t path) {
    if (nw_path_get_status(path) == nw_path_status_satisfied) state->store(Access::Allowed);
    else if (nw_path_get_unsatisfied_reason(path) == nw_path_unsatisfied_reason_local_network_denied) state->store(Access::Denied);
  });
  nw_connection_start(connection);
}

Probe::~Probe()
{
  if (FImpl->connection == nullptr) return;
  nw_connection_cancel(FImpl->connection);
  nw_release(FImpl->connection);
}

Access Probe::access() const
{
  const QString s = scripted();
  if (s.isEmpty()) return FImpl->state->load();
  bool timed = false;
  const int ms = s.toInt(&timed);
  return (timed && FImpl->clock.elapsed() >= ms) ? Access::Allowed : Access::Denied;
}

#else

bool applies() { return false; }
Probe::Probe(const std::string &, int) : FImpl(new Impl) {}
Probe::~Probe() {}
Access Probe::access() const { return Access::Unknown; }

#endif

}
