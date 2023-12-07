#include <gflags/gflags.h>

#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

DEFINE_string(cfg, "app.json", "app config path");

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  gsched::AppConfig cfg =
      gsched::GschedConfig::FromFile<gsched::AppConfig>(FLAGS_cfg);
  GSCHED_LOG(INFO) << "app config: " << std::endl
                   << gsched::GschedConfig::Dump(cfg, 2) << std::endl;

  return 0;
}
