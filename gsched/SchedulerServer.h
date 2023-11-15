#pragma once
#include <algorithm>
#include <unordered_map>
#include <vector>

#include <asio.hpp>

#include "AppConfig.h"
#include "Process.h"
#include "SchedulerPolicy.h"
#include "SchedulerProxy.h"
#include "common.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = SchedulerProxy<Protocol>;

  AppConfig cfg_;
  SchedulerPolicy policy_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  std::unordered_map<std::string, std::weak_ptr<proxy_type>> identity2proxy_;
  // TODO: join auto
  std::vector<Process> clients_;

public:
  SchedulerServer(AppConfig cfg, asio::io_context &ctx)
      : cfg_(std::move(cfg)), policy_(cfg_), ctx_(ctx),
        acceptor_(ctx_, GSCHED_SERVER_PATH) {
    Start();
  }

  bool HandleConnect(proxy_type *proxy) {
    proxy->OnAskRun([this, proxy]() { return HandleAskRun(proxy); });
    proxy->OnDisconnect([this, proxy]() { HandleDisconnect(proxy); });

    proxy->SendConnect();

    identity2proxy_.emplace(proxy->GetIdentity(), proxy->shared_from_this());
    return true;
  }
  bool HandleAskRun(proxy_type *proxy) {
    policy_.EnqueueAskRun(proxy->GetIdentity());
    while (auto ident = policy_.NextRunnable()) {
      auto proxy = identity2proxy_[ident.value()].lock();
      if (proxy) {
        proxy->SendAskRun();
      } else {
        // TODO: warning
        identity2proxy_.erase(ident->erase());
      }
    }
    return true;
  }
  void HandleDisconnect(proxy_type *proxy) {
    proxy->SendDisconnect();

    identity2proxy_.erase(proxy->GetIdentity());
  }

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
    std::transform(
        cfg_.node_cfg.nodes.begin(), cfg_.node_cfg.nodes.end(),
        std::back_inserter(clients), [&](auto &&item) {
          auto &&identity = item.first;
          auto &&entry = item.second;
          std::vector<std::string> args{
              "gsched_loader", "--identity",       identity,
              "--server",      GSCHED_SERVER_PATH, "--cfg",
              entry.Dump(),    "--conn",           cfg_.conn_cfg.Dump()};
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
