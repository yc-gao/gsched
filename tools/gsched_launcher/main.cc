#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

DEFINE_string(cfg, "app.json", "app config path");

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  gsched::AppConfig cfg = gsched::AppConfig::FromFile(FLAGS_cfg);
  GSCHED_LOG(INFO) << cfg.Dump(2);

  return 0;
}
