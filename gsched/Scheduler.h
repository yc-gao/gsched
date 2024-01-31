#pragma once
#include <string>

#include "asio/io_context.hpp"

#include "gsched/AppConfig.h"

namespace gsched {

class SchedulerServer {
public:
  SchedulerServer(asio::io_context *ctx, gsched::AppConfig cfg) {
    // TODO:
  }
};

class SchedulerClient {
public:
  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  std::string node) {
    // TODO:
  }
};

} // namespace gsched
