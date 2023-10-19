#pragma once
#include <glog/logging.h>

namespace gsched {
bool InitLogging(const char *comm) {
  google::InitGoogleLogging(comm);
  return true;
}
} // namespace gsched
