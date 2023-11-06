#pragma once
#include <chrono>

#include <boost/optional.hpp>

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

  boost::optional<std::pair<std::chrono::nanoseconds, std::string>>
  GetNextRunnable() {
    if (clients2run_.empty()) {
      return {};
    } else {
      auto item = clients2run_.front();
      clients2run_.erase(clients2run_.begin());
      return std::make_pair(std::chrono::nanoseconds(0), item);
    }
  }
};

} // namespace gsched
