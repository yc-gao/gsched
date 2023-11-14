#pragma once
#include <asio.hpp>

#include "AppConfig.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  AppConfig cfg_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

public:
  SchedulerServer(AppConfig cfg, asio::io_context &ctx)
      : cfg_(std::move(cfg)), ctx_(ctx), acceptor_(ctx_) {
    Start();
  }

  void Start() {
    acceptor_.async_accept([](const asio::error_code &error,
                              typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (error) {
        LOG(ERROR) << "SchedulerServer accept error, msg: " << error.message();
      } else {
      }
    });
  }

  void Shutdown() { acceptor_.cancel(); }
};

} // namespace gsched
