#pragma once
#include <asio.hpp>

#include <functional>
#include <memory>

#include "AppConfig.h"
#include "Process.h"

namespace gsched {

class SchedulerClient {
public:
  SchedulerClient(const std::string &server, const std::string &node) {}
  void Shutdown() {}
  void Run() {}
};

class SchedulerServer {
  const AppConfig &app_cfg_;

public:
  SchedulerServer(const AppConfig &cfg) : app_cfg_(cfg) {}
  void Shutdown() {}
  void Run() {}
};

} // namespace gsched
