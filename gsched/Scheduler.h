#pragma once
#include <vector>

#include "asio/io_context.hpp"

#include "gsched/AppConfig.h"

namespace gsched {

class SchedulerClient {
public:
  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  std::vector<std::string> nodes) {
    // TODO:
  }
};

} // namespace gsched
