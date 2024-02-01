#pragma once
#include <memory>
#include <string>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

namespace scheduler_detail {

class SchedulerEndpoint
    : public std::enable_shared_from_this<SchedulerEndpoint> {
  asio::local::stream_protocol::socket sock_;

  SchedulerEndpoint(asio::local::stream_protocol::socket sock)
      : sock_(std::move(sock)) {}

public:
  asio::local::stream_protocol::socket &Socket() { return sock_; }
  static std::shared_ptr<SchedulerEndpoint>
  Create(asio::local::stream_protocol::socket sock) {
    return std::shared_ptr<SchedulerEndpoint>(
        new SchedulerEndpoint(std::move(sock)));
  }
  static std::shared_ptr<SchedulerEndpoint> Create(asio::io_context *ctx) {
    return Create(asio::local::stream_protocol::socket(*ctx));
  }
  static std::shared_ptr<SchedulerEndpoint> Create(asio::io_context &ctx) {
    return Create(&ctx);
  }
};

} // namespace scheduler_detail

class SchedulerServer {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  asio::local::stream_protocol::acceptor acceptor_;

  void DoAccept() {
    acceptor_.async_accept([this](const asio::error_code &ec,
                                  asio::local::stream_protocol::socket peer) {
      if (ec == asio::error::operation_aborted) {
        return;
      }
      GSCHED_CHECK(!ec) << ec.message();
      if (!ec) {
        auto client =
            scheduler_detail::SchedulerEndpoint::Create(std::move(peer));
        // TODO:
      }
    });
  }

public:
  SchedulerServer(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), acceptor_(*ctx_, GSCHED_SERVER_PATH) {
    DoAccept();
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

  asio::steady_timer timer_;

  std::unique_ptr<Component> comp_;

  template <typename F>
  void DoConnect(asio::local::stream_protocol::endpoint endpoint, F &&cb,
                 int retry = 10) {
    auto server = scheduler_detail::SchedulerEndpoint::Create(ctx_);
    server->Socket().async_connect(
        endpoint, [this, server, endpoint, cb = std::forward<F>(cb),
                   retry](const asio::error_code &ec) mutable {
          if (!ec) {
            cb(ec, server);
          } else {
            if (retry > 0) {
              timer_.expires_after(std::chrono::milliseconds(100));
              timer_.async_wait([this, endpoint, cb = std::forward<F>(cb),
                                 retry](const asio::error_code &ec) mutable {
                if (ec == asio::error::operation_aborted) {
                  return;
                }
                GSCHED_CHECK(!ec) << ec.message();
                DoConnect(endpoint, std::forward<F>(cb), retry - 1);
              });
            } else {
              cb(ec, nullptr);
            }
          }
        });
  }

public:
  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  gsched::NodeConfig node)
      : ctx_(ctx), cfg_(std::move(cfg)), node_(std::move(node)), timer_(*ctx_),
        comp_(ComponentRegistry::Instance()->CreateComponent(node_.library,
                                                             node_.component)) {
    DoConnect(GSCHED_SERVER_PATH,
              [](const asio::error_code &ec,
                 std::shared_ptr<scheduler_detail::SchedulerEndpoint> server) {
                // TODO: impl
              });
    // TODO: impl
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
