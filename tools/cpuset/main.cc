#include <iostream>

#include <gflags/gflags.h>

#include "utils.h"

DEFINE_string(cpus, "", "bind job to cpu, split task using --");

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  if (!FLAGS_cpus.empty()) {
    if (int code = DoBind(FLAGS_cpus)) {
      return code;
    }
  }

  return DoExec(argv + 1);
}
