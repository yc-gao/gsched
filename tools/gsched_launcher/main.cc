#include <iostream>

#include <gflags/gflags.h>
#include <gsched/gsched.h>

DEFINE_string(app, "", "app entry config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argv[0]);

  CHECK(!FLAGS_app.empty()) << "undefined config file";
  gsched::AppConfig cfg = gsched::AppConfig::FromJson(FLAGS_app);
  CHECK(cfg.CheckValid()) << "invalid app cfg";
  LOG(INFO) << "config: " << std::endl << cfg << std::endl;

  gsched::Scheduler s(cfg);
  CHECK(s.LaunchNodes()) << "launch node failed";
  return s.Run();
}
