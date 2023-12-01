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

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  AppConfig cfg_;
  SchedulerPolicy policy_;

  std::unordered_map<std::string, std::shared_ptr<proxy_type>> node2proxy_;
  // TODO: join auto
  std::vector<Process> clients_;

public:
  SchedulerServer(asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH), timer_(ctx_),
        cfg_(std::move(cfg)), policy_(ctx_, cfg_, [this](std::string node) {
          HandleTrigger(std::move(node));
        }) {}

  void HandleFailure(proxy_type *proxy, const std::error_code &ec) {}
  bool HandleConnect(proxy_type *proxy) {
    proxy->OnAskRun([this, proxy]() { return HandleAskRun(proxy); });
    proxy->OnDisconnect([this, proxy]() { HandleDisconnect(proxy); });
    proxy->SendConnect();

    node2proxy_.emplace(proxy->GetNode(), proxy->shared_from_this());
    return true;
  }
  bool HandleAskRun(proxy_type *proxy) {
    policy_.OnAskRun(proxy->GetNode());
    return true;
  }
  void HandleDisconnect(proxy_type *proxy) { proxy->Close(); }

  void HandleTrigger(std::string node) { node2proxy_.at(node)->SendAskRun(); }

  void StartAccept() {
    acceptor_.async_accept(
        [this](const asio::error_code &error, typename Protocol::socket peer) {
          if (!error) {
            auto proxy = proxy_type::Create(std::move(peer));
            proxy->OnConnect(
                [this, proxy = proxy.get()]() { return HandleConnect(proxy); });
            proxy->OnFailure(
                [this, proxy = proxy.get()](const std::error_code &ec) {
                  HandleFailure(proxy, ec);
                });
            proxy->StartRecvLoop();
            StartAccept();
          } else {
            if (error != asio::error::operation_aborted) {
              GSCHED_LOG(ERROR) << "accept failed, msg: " << error.message();
            }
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
