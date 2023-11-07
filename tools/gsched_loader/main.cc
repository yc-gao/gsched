#include <csignal>
#include <functional>
#include <iostream>

#include <gflags/gflags.h>
#include <gsched/gsched.h>

DEFINE_string(identity, "", "identity to run");
DEFINE_string(library, "", "name to run");
DEFINE_string(scheduler, "", "name to run");
DEFINE_string(params, "", "params in json");
DEFINE_string(connections, "", "params in json");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  CHECK(gsched::ComponentRegistry::Instance().LoadModule(FLAGS_library))
      << "load module \"" << FLAGS_library << "\" failed";

  gsched::SchedulerClient client(FLAGS_scheduler, FLAGS_identity, FLAGS_params,
                                 FLAGS_connections);
  gsched::Signal(SIGINT, [&](int sig) { client.Shutdown(); });
  client.Run();
  return 0;
}
