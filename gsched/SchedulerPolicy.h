#pragma once
#include <chrono>
#include <queue>

#include <boost/optional.hpp>

#include "AppConfig.h"

namespace gsched {

class SchedulerPolicy {
  struct Entry {
    std::string identity;
    std::chrono::time_point<std::chrono::steady_clock> next_time;
    std::chrono::nanoseconds period;
  };
  struct EntryCompare {
    bool operator()(const Entry &lhs, const Entry &rhs) const {
      return lhs.identity.compare(rhs.identity) < 0;
    }
  };

  const AppConfig &cfg_;
  std::priority_queue<Entry, std::vector<Entry>, EntryCompare> runq_;

public:
  SchedulerPolicy(const AppConfig &cfg) : cfg_(cfg) {}

  void EnqueueAskRun(std::string identity) {
    runq_.emplace(Entry{std::move(identity)});
  }

  boost::optional<std::pair<std::string, std::chrono::nanoseconds>>
  NextRunnable() {
    if (runq_.empty()) {
      return {};
    }
    std::string identity = runq_.top().identity;
    runq_.pop();
    return std::make_pair(std::move(identity), std::chrono::nanoseconds(0));
  }
};

} // namespace gsched
