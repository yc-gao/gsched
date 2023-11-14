#include <csignal>
#include <functional>
#include <iostream>

#include <gflags/gflags.h>
#include <gsched/gsched.h>

DEFINE_string(identity, "", "identity to run");
DEFINE_string(scheduler, "", "name to run");
DEFINE_string(cfg, "", "params in json");
DEFINE_string(conns, "", "params in json");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  gsched::NodeConfig::Entry cfg =
      gsched::NodeConfig::Entry::FromString(FLAGS_cfg);
  gsched::ConnConfig conn_cfg = gsched::ConnConfig::FromString(FLAGS_conns);
  LOG(INFO) << "node config: " << std::endl << cfg.Dump(2) << std::endl;
  LOG(INFO) << "conn config: " << std::endl << conn_cfg.Dump(2) << std::endl;

  CHECK(gsched::ComponentRegistry::Instance().LoadModule(cfg.library))
      << "load module \"" << cfg.library << "\" failed";

  gsched::SchedulerClient client(FLAGS_scheduler, FLAGS_identity,
                                 std::move(cfg), std::move(conn_cfg));
  gsched::Signal(SIGINT, [&](int sig) { client.Shutdown(); });
  client.Run();
  return 0;
}
