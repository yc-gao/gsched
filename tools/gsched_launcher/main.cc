#include <iostream>

#include <gflags/gflags.h>
#include <gsched/gsched.h>

int main(int argc, char *argv[]) {
  gflags::ParseCommandLineFlags(&argc, &argv, true);
  gsched::Init(argv[0]);

  LOG(INFO) << "hello world!!!";
  return 0;
}
