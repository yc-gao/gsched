#pragma once
#include <vector>

#include "asio/io_context.hpp"

#include "gsched/AppConfig.h"

namespace gsched {

class SchedulerClient {
  asio::io_context &ctx_;

  bool running_{true};

public:
  // TODO:
  SchedulerClient(asio::io_context &ctx, NodeConfig node,
                  std::vector<ConnConfig> conns)
      : ctx_(ctx) {}

  void Stop() { running_ = false; }
};
} // namespace gsched
