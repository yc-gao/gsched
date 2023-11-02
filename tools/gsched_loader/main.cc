#include <csignal>
#include <functional>
#include <iostream>

#include <gflags/gflags.h>
#include <gsched/gsched.h>

DEFINE_string(identity, "", "identity to run");
DEFINE_string(library, "", "name to run");
DEFINE_string(scheduler, "", "name to run");

namespace {

std::function<void(int)> g_shandler;
void signal_handler(int signal) { g_shandler(signal); }
void InitSignal() {
  std::signal(SIGINT, signal_handler);
  std::signal(SIGTERM, signal_handler);
}

} // namespace

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  gsched::Init(argv[0]);
  InitSignal();

  CHECK(!FLAGS_library.empty()) << "empty library";
  gsched::ComponentFactory::Instance().LoadModule(FLAGS_library);

  gsched::SchedulerClient client(FLAGS_scheduler, FLAGS_identity);
  g_shandler = [&](int) { client.Shutdown(); };
  client.Run();
  return 0;
}
