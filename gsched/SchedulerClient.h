#pragma once
#include <string>

#include <asio.hpp>

#include "AppConfig.h"

namespace gsched {

class SchedulerClient {
public:
  SchedulerClient(const std::string &server, const std::string &identity,
                  NodeConfig::Entry cfg, asio::io_context &ctx) {}
  void Shutdown() {}
};

} // namespace gsched
