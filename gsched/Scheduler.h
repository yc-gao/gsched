#pragma once
#include <memory>
#include <string>

#include "asio/io_context.hpp"

#include "gsched/AppConfig.h"
#include "gsched/Component.h"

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
  std::unique_ptr<Component> comp_;

public:
  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  gsched::NodeConfig node_cfg)
      : comp_(ComponentRegistry::Instance()->CreateComponent(
            node_cfg.library, node_cfg.component)) {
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

} // namespace gsched
