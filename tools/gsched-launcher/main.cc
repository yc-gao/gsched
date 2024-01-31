#include "gflags/gflags.h"

#include "gsched/gsched.h"

DEFINE_string(cfg, "", "app config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);

  auto cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  // TODO:
  return 0;
}
