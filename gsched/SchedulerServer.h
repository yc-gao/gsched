#pragma once
#include <algorithm>
#include <vector>

#include <asio.hpp>

#include "AppConfig.h"
#include "Process.h"
#include "SchedulerProxy.h"
#include "common.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = SchedulerProxy<Protocol>;

  AppConfig cfg_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  // TODO: join auto
  std::vector<Process> clients_;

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

  void StartAccept() {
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
        StartAccept();
      }
    });
  }
  void StartClients() {
    std::vector<Process> clients;
    std::transform(cfg_.node_cfg.nodes.begin(), cfg_.node_cfg.nodes.end(),
                   std::back_inserter(clients), [&](auto &&item) {
                     auto &&identity = item.first;
                     auto &&entry = item.second;
                     std::vector<std::string> args{
                         "gsched_loader", "--identity",       identity,
                         "--server",      GSCHED_SERVER_PATH, "--cfg",
                         entry.Dump()};
                     return Process::Create(args);
                   });
    using std::swap;
    swap(clients_, clients);
  }

  void Start() {
    StartAccept();
    StartClients();
  }

  void Shutdown() { acceptor_.cancel(); }
};

} // namespace gsched
