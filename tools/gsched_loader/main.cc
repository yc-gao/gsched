#include <csignal>

#include "gsched/AppConfig.h"
#include "gsched/gsched.h"
#include "gsched/logging.h"

DEFINE_string(node, "{}", "node config");
DEFINE_string(conns, "[]", "conn config");

int main(int argc, char *argv[]) {
  std::signal(SIGINT, SIG_IGN);
  std::signal(SIGTERM, SIG_IGN);

  gsched::Init(argc, argv);

  return 0;
}
