#pragma once
#include "gsched/AppConfig.h"

namespace gsched {

class Scheduler {
  const AppConfig &app_cfg_;

public:
  Scheduler(const AppConfig &cfg) : app_cfg_(cfg) {}
};

} // namespace gsched
