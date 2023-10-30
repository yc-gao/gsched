#include <csignal>
#include <functional>
#include <iostream>

#include <gflags/gflags.h>
#include <gsched/gsched.h>

DEFINE_string(app, "", "app entry config");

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

  CHECK(!FLAGS_app.empty()) << "undefined config file";
  gsched::AppConfig cfg = gsched::AppConfig::FromJson(FLAGS_app);
  CHECK(cfg.CheckValid()) << "invalid app cfg";
  LOG(INFO) << "config: " << std::endl << cfg << std::endl;

  gsched::SchedulerServer s(cfg);
  g_shandler = [&](int) { s.Shutdown(); };
  s.Run();
  return 0;
}
