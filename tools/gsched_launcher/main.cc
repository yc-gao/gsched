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
  gsched::AppConfig cfg = gsched::AppConfig::FromJson(FLAGS_app);
  CHECK(cfg.CheckValid()) << "invalid app cfg";
  LOG(INFO) << "config: " << std::endl << cfg << std::endl;

  gsched::SchedulerServer s(cfg);
  gsched::Signal(SIGINT, [&](int sig) { s.Shutdown(); });
  s.Run();
  return 0;
}
