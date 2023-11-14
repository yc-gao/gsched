#pragma once
#include <asio.hpp>

#include "AppConfig.h"
#include "SchedulerProxy.h"
#include "common.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = SchedulerProxy<Protocol>;

  AppConfig cfg_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

public:
  SchedulerServer(AppConfig cfg, asio::io_context &ctx)
      : cfg_(std::move(cfg)), ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH) {
    Start();
  }

  bool HandleConnect(proxy_type *proxy) {
    proxy->OnAskRun([this, proxy]() { return HandleAskRun(proxy); });
    proxy->OnDisconnect([this, proxy]() { HandleDisconnect(proxy); });

    proxy->SendConnect();
    return true;
  }
  bool HandleAskRun(proxy_type *proxy) {
    proxy->SendAskRun();
    return true;
  }
  void HandleDisconnect(proxy_type *proxy) { proxy->SendDisconnect(); }

  void Start() {
    acceptor_.async_accept([this](const asio::error_code &error,
                                  typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (error) {
        LOG(ERROR) << "SchedulerServer accept error, msg: " << error.message();
      } else {
        auto proxy = proxy_type::Create(std::move(peer));
        proxy->OnConnect(
            [this, proxy = proxy.get()]() { return HandleConnect(proxy); });
        proxy->StartRecv();
      }
    });
  }

  void Shutdown() { acceptor_.cancel(); }
};

} // namespace gsched
