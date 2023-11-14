#pragma once
#include <asio.hpp>

#include "AppConfig.h"
#include "SchedulerProxy.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = SchedulerProxy<Protocol>;

  AppConfig cfg_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

public:
  SchedulerServer(AppConfig cfg, asio::io_context &ctx)
      : cfg_(std::move(cfg)), ctx_(ctx), acceptor_(ctx_) {
    Start();
  }

  bool HandleConnect(proxy_type *proxy) {
    proxy->SendConnect();
    return true;
  }
  bool HandleAskRun(proxy_type *proxy) {
    proxy->SendAskRun();
    return true;
  }
  void HandleDisconnect(proxy_type *proxy) { proxy->SendDisconnect(); }

  void HandleClient(typename Protocol::socket peer) {
    auto client = proxy_type::Create(std::move(peer));
    client->OnConnect(
        [this, client = client.get()]() { return HandleConnect(client); });
    client->OnAskRun(
        [this, client = client.get()]() { return HandleAskRun(client); });
    client->OnDisconnect(
        [this, client = client.get()]() { HandleDisconnect(client); });
    client->StartRecv();
  }

  void Start() {
    acceptor_.async_accept([this](const asio::error_code &error,
                                  typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (error) {
        LOG(ERROR) << "SchedulerServer accept error, msg: " << error.message();
      } else {
        HandleClient(std::move(peer));
      }
    });
  }

  void Shutdown() { acceptor_.cancel(); }
};

} // namespace gsched
