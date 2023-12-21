#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

DEFINE_string(node, "{}", "node config");
DEFINE_string(conns, "[]", "conn config");

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);

  return 0;
}
