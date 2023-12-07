#include "gsched.h"

namespace gsched {

void Init(int argc, char *argv[]) {
  google::InitGoogleLogging(argv[0]);
  gflags::ParseCommandLineFlags(&argc, &argv, true);
}

} // namespace gsched
