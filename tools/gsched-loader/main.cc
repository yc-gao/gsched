#include "gflags/gflags.h"

#include "gsched/gsched.h"

DEFINE_string(cfg, "", "app config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);

  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  GSCHED_INFO << "[loader] cfg: " << cfg.ToString() << std::endl;
  return 0;
}
