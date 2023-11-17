#pragma once
#include <boost/optional.hpp>
#include <queue>

#include "AppConfig.h"

namespace gsched {

class SchedulerPolicy {
  const AppConfig &cfg_;

  std::queue<std::string> runq_;

public:
  SchedulerPolicy(const AppConfig &cfg) : cfg_(cfg) {}

  void EnqueueAskRun(std::string identity) {
    runq_.emplace(std::move(identity));
  }

  boost::optional<std::pair<std::string, std::chrono::nanoseconds>>
  NextRunnable() {
    if (runq_.empty()) {
      return {};
    }
    std::string identity = runq_.front();
    runq_.pop();
    return std::make_pair(std::move(identity), std::chrono::nanoseconds(0));
  }
};

} // namespace gsched
