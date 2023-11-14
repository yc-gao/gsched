#pragma once
#include <asio.hpp>

#include "AppConfig.h"

namespace gsched {

class SchedulerServer {
  AppConfig cfg_;

  asio::io_context &ctx_;

public:
  SchedulerServer(AppConfig cfg, asio::io_context &ctx)
      : cfg_(std::move(cfg)), ctx_(ctx) {}

  void Shutdown() {}
};

} // namespace gsched
