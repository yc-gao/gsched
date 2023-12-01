#pragma once
#include <chrono>
#include <functional>
#include <iostream>
#include <unordered_map>

#include <asio.hpp>

#include "gsched/config/config.h"
#include "gsched/support/logging.h"

namespace gsched {

class SchedulerPolicy {
  asio::io_context &ctx_;

  std::function<void(std::string)> tcb_;

public:
  template <typename F>
  SchedulerPolicy(asio::io_context &ctx, AppConfig cfg, F &&cb)
      : ctx_(ctx), tcb_(std::forward<F>(cb)) {}

  void OnAskRun(std::string node) { tcb_(std::move(node)); }
};

} // namespace gsched
