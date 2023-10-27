#pragma once
#include "AppConfig.h"

namespace gsched {

class Scheduler {
  const AppConfig &cfg_;

public:
  Scheduler(const AppConfig &cfg) : cfg_(cfg) {}
  bool LaunchNodes() { return true; }
  int Run() { return 1; }
};

} // namespace gsched
