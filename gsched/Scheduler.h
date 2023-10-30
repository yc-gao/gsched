#pragma once
#include <asio.hpp>

#include <functional>
#include <memory>

#include "AppConfig.h"
#include "Process.h"
#include "logging.h"

namespace gsched {

class SchedulerClient {
  asio::io_context ctx_;

public:
  SchedulerClient(const std::string &server, const std::string &node) {}
  void Shutdown() { ctx_.stop(); }
  void Run() { ctx_.run(); }
};

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  class ClientProxy : public std::enable_shared_from_this<ClientProxy> {
    using Pointer = std::shared_ptr<ClientProxy>;

    asio::io_context &ctx_;
    Protocol::socket socket_;

  public:
    ClientProxy(asio::io_context &ctx, Protocol::socket peer)
        : ctx_(ctx), socket_(std::move(peer)) {}

    void Start() {}

    static Pointer Create(asio::io_context &ctx, Protocol::socket peer) {
      return Pointer(new ClientProxy(ctx, std::move(peer)));
    }
  };

  asio::io_context ctx_;
  Protocol::acceptor acceptor_;
  const AppConfig &app_cfg_;

public:
  SchedulerServer(const AppConfig &cfg)
      : acceptor_(ctx_, "/tmp/scheduler.sock"), app_cfg_(cfg) {
    acceptor_.set_option(asio::socket_base::reuse_address(true));
    Start();
  }

  void Start() {
    acceptor_.async_accept(
        ctx_, [this](const asio::error_code &error, Protocol::socket peer) {
          if (error) {
            LOG(INFO) << error.message();
            return;
          }
          auto client = ClientProxy::Create(ctx_, std::move(peer));
          client->Start();
          Start();
        });
  }

  void Shutdown() { ctx_.stop(); }
  void Run() { ctx_.run(); }
};

} // namespace gsched
