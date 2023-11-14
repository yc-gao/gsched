#include <csignal>
#include <functional>
#include <iostream>

#include <gflags/gflags.h>
#include <gsched/gsched.h>

DEFINE_string(app, "", "app entry config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  CHECK(!FLAGS_app.empty()) << "undefined config file";
  gsched::AppConfig cfg = gsched::AppConfig::FromFile(FLAGS_app);
  LOG(INFO) << "config: " << std::endl << cfg.Dump(2) << std::endl;

  gsched::SchedulerServer s(std::move(cfg));
  gsched::Signal(SIGINT, [&](int sig) { s.Shutdown(); });
  s.Run();
  return 0;
}
