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
  NextRunnable(std::chrono::time_point<std::chrono::steady_clock> cur_time) {
    if (runq_.empty()) {
      return {};
    }
    auto entry = runq_.top();
    if (entry.next_time <= cur_time) {
      runq_.pop();
      return std::make_pair(entry.identity, std::chrono::nanoseconds(0));
    } else {
      return std::make_pair<std::string, std::chrono::nanoseconds>(
          "", entry.next_time - cur_time);
    }
  }
};

} // namespace gsched
