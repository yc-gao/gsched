#include "gsched/gsched.h"
#include "gsched/logging.h"

int main(int argc, char *argv[]) {
  gsched::Init(argc, argv);
  GSCHED_LOG(INFO) << "hello world!!!" << std::endl;
  return 0;
}
