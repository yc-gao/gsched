#include "gsched.h"

#include "gflags/gflags.h"

#include "logging.h"

namespace gsched {

void Init(int argc, char *argv[]) {
  InitLogging(argv[0]);
  gflags::ParseCommandLineFlags(&argc, &argv, true);
}

} // namespace gsched
