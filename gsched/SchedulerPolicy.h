#pragma once
#include <chrono>
#include <queue>

#include "config/config.h"

namespace gsched {

class SchedulerPolicy {
  struct Entry {
    std::string node;
    std::chrono::time_point<std::chrono::steady_clock> next_time;
    std::chrono::nanoseconds period;
  };
  struct EntryCompare {
    bool operator()(const Entry &lhs, const Entry &rhs) const {
      return lhs.next_time < rhs.next_time;
    }
  };

  const AppConfig &cfg_;
  std::priority_queue<Entry, std::vector<Entry>, EntryCompare> runq_;

public:
  SchedulerPolicy(const AppConfig &cfg) : cfg_(cfg) {}

  void EmitAskRun(std::string node) { runq_.emplace(Entry{std::move(node)}); }

  // {"", 0} for nan
  std::pair<std::string, std::chrono::nanoseconds> NextRunnable() {
    auto cur_time = std::chrono::steady_clock::now();
    if (runq_.empty()) {
      return {"", std::chrono::nanoseconds(0)};
    }
    auto entry = runq_.top();
    if (entry.next_time <= cur_time) {
      runq_.pop();
      return std::make_pair(entry.node, std::chrono::nanoseconds(0));
    } else {
      return std::make_pair<std::string, std::chrono::nanoseconds>(
          "", entry.next_time - cur_time);
    }
  }
};

} // namespace gsched
