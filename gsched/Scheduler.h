#pragma once
#include <string>

#include "asio/io_context.hpp"

#include "gsched/AppConfig.h"

namespace gsched {

class SchedulerServer {
public:
  SchedulerServer(asio::io_context *ctx, gsched::AppConfig cfg) {
    (void)ctx;
    (void)cfg;
    // TODO:
  }
  void Stop() {
    // TODO: impl
  }
  template <typename F> void OnStop(F &&cb) {
    (void)cb;
    // TODO: impl
  }
  bool Stopped() const {
    return false;
    // TODO: impl
  }
};

class SchedulerClient {
public:
  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  std::string node) {
    (void)ctx;
    (void)cfg;
    (void)node;
    // TODO:
  }
  void Stop() {
    // TODO: impl
  }
  template <typename F> void OnStop(F &&cb) {
    (void)cb;
    // TODO: impl
  }
  bool Stopped() const {
    return false;
    // TODO: impl
  }
};

} // namespace gsched
