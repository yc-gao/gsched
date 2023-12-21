#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

DEFINE_string(cfg, "app.json", "app config path");

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  return 0;
}
