#pragma once
#include <string>

#include <asio.hpp>

#include "AppConfig.h"

namespace gsched {

class SchedulerClient {
  std::string server_;
  std::string identity_;
  NodeConfig::Entry cfg_;

  asio::io_context &ctx_;

public:
  SchedulerClient(const std::string &server, const std::string &identity,
                  NodeConfig::Entry cfg, asio::io_context &ctx)
      : server_(server), identity_(identity), cfg_(std::move(cfg)), ctx_(ctx) {
    Start();
  }

  void Start() {}

  void Shutdown() {}
};

} // namespace gsched
