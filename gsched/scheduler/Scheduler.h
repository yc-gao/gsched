#pragma once
#include "gsched/AppConfig.h"

namespace gsched {

class Scheduler {
  const AppConfig &app_cfg_;

  std::vector<std::string> clients2run_;

public:
  Scheduler(const AppConfig &cfg) : app_cfg_(cfg) {}

  void EnqueueAskRun(const std::string &identity) {
    clients2run_.emplace_back(identity);
  }
  std::vector<std::string> RunnableSet() {
    std::vector<std::string> tmp;
    std::swap(tmp, clients2run_);
    return tmp;
  }
};

} // namespace gsched
