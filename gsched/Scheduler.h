#pragma once
#include <memory>
#include <string>

#include "asio/io_context.hpp"

#include "gsched/AppConfig.h"
#include "gsched/Component.h"

namespace gsched {

namespace scheduler_detail {

class SchedulerEndpoint {
  asio::io_context *ctx_;

public:
  SchedulerEndpoint(asio::io_context *ctx) : ctx_(ctx) {
    // TODO:
  }

  void StartClient() {
    // TODO:
  }
  void StartServer() {
    // TODO:
  }
};

} // namespace scheduler_detail

class SchedulerServer {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  scheduler_detail::SchedulerEndpoint server_endpoint_;

public:
  SchedulerServer(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), server_endpoint_(ctx_) {
    server_endpoint_.StartServer();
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
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;
  const gsched::NodeConfig node_;

  scheduler_detail::SchedulerEndpoint cilent_endpoint_;
  std::unique_ptr<Component> comp_;

public:
  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  gsched::NodeConfig node)
      : ctx_(ctx), cfg_(std::move(cfg)), node_(std::move(node)),
        cilent_endpoint_(ctx_),
        comp_(ComponentRegistry::Instance()->CreateComponent(node_.library,
                                                             node_.component)) {
    cilent_endpoint_.StartClient();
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
