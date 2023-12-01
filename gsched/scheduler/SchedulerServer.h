#pragma once
#include <algorithm>
#include <unordered_map>
#include <vector>

#include <asio.hpp>

#include "SchedulerPolicy.h"
#include "SchedulerProxy.h"
#include "gsched/common.h"
#include "gsched/config/config.h"
#include "gsched/support/Process.h"
#include "gsched/support/StringUtils.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = SchedulerProxy<Protocol>;

  AppConfig cfg_;
  SchedulerPolicy policy_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  std::unordered_map<std::string, std::shared_ptr<proxy_type>> node2proxy_;
  // TODO: join auto
  std::vector<Process> clients_;

public:
  SchedulerServer(AppConfig cfg, asio::io_context &ctx)
      : cfg_(std::move(cfg)), policy_(cfg_), ctx_(ctx),
        acceptor_(ctx_, GSCHED_SERVER_PATH), timer_(ctx_) {
    Start();
  }

  bool HandleConnect(proxy_type *proxy) {
    proxy->OnAskRun([this, proxy]() { return HandleAskRun(proxy); });
    proxy->OnDisconnect([this, proxy]() { HandleDisconnect(proxy); });

    node2proxy_.emplace(proxy->GetNode(), proxy->shared_from_this());
    proxy->SendConnect();
    return true;
  }
  void TrySchedule() {
    timer_.cancel();
    while (true) {
      auto runnable = policy_.NextRunnable();
      if (runnable.first.empty()) {
        break;
      } else if (runnable.second.count()) {
        timer_.expires_after(runnable.second);
        timer_.async_wait([this, runnable](const asio::error_code &error) {
          if (!error) {
            TrySchedule();
          }
        });
        break;
      } else {
        auto proxy = node2proxy_[runnable.first];
        proxy->SendAskRun();
      }
    }
  }

  bool HandleAskRun(proxy_type *proxy) {
    policy_.EmitAskRun(proxy->GetNode());
    TrySchedule();
    return true;
  }
  void HandleDisconnect(proxy_type *proxy) { proxy->Close(); }

  void StartAccept() {
    acceptor_.async_accept(
        [this](const asio::error_code &error, typename Protocol::socket peer) {
          if (error == asio::error::operation_aborted) {
            return;
          }
          if (error) {
            GSCHED_LOG(ERROR) << "accept error, msg: " << error.message();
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
          auto &&node = item.first;
          auto &&entry = item.second;
          std::vector<std::string> args;
          {
            auto tmp = StringUtils::Join(cfg_.sche_cfg.bind[node].cpu, ",");
            if (!tmp.empty()) {
              args.insert(args.end(), {"taskset", "-c", tmp});
            }
          }
          args.insert(args.end(), {"gsched_loader", "--node", node, "--server",
                                   GSCHED_SERVER_PATH, "--cfg", entry.Dump(),
                                   "--conn", cfg_.conn_cfg.Dump()});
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
