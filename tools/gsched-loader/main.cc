#include "gflags/gflags.h"

#include "gsched/gsched.h"

DEFINE_string(cfg, "", "app config");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argc, argv);
  return 0;
}
