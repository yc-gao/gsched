#include "gsched.h"

#include <csignal>

#include <boost/signals2.hpp>

namespace gsched {

namespace {
boost::signals2::signal<void(int)> g_handlers;

bool InitSignal() {
  std::signal(SIGINT, [](int sig) { g_handlers(sig); });
  return true;
}

} // namespace

void Signal(int sig, std::function<void(int)> handler) {
  CHECK(sig == SIGINT) << "unsupport signal: " << sig;
  g_handlers.connect(std::move(handler));
}

bool Init(const char *comm) {
  InitLogging(comm);
  InitSignal();
  return true;
}

} // namespace gsched
