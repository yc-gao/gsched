#pragma once

#include <memory>
#include <unordered_map>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "Proxy.h"
#include "SchedulerPolicy.h"
#include "gsched/AppConfig.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  using client_proxy = scheduler_detail::BaseProxy<Protocol>;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  const gsched::AppConfig cfg_;
  SchedulerPolicy policy_;

  std::unordered_map<std::string, std::shared_ptr<client_proxy>> name2proxy_;
  bool running_{true};

public:
  SchedulerServer(asio::io_context &ctx, gsched::AppConfig cfg)
      : ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH), cfg_(std::move(cfg)),
        policy_(ctx_, cfg_, [this](const std::string &node) {
          name2proxy_.at(node)->SendAskrun();
        }) {
    DoAccept();
  }

  void DoAccept(int count = 0) {
    if (count >= cfg_.nodes.size() || !running_) {
      return;
    }
    acceptor_.async_accept([this, count](const asio::error_code &ec,
                                         Protocol::socket sock) {
      GSCHED_CHECK(!ec);
      auto proxy = client_proxy::Create(std::move(sock));
      proxy->OnConnect([this, proxy = proxy.get()]() { HandleConnect(proxy); });
      proxy->StartRecv();

      DoAccept(count + 1);
    });
  }

  void HandleConnect(client_proxy *proxy) {
    proxy->OnAskrun([this, proxy]() { HandleAskrun(proxy); });
    proxy->OnDisconnect([this, proxy]() { HandleDisconnect(proxy); });

    name2proxy_.emplace(proxy->Node(), proxy->shared_from_this());
    if (name2proxy_.size() == cfg_.nodes.size()) {
      for (auto &item : name2proxy_) {
        item.second->SendConnect();
      }
    }
  }
  void HandleAskrun(client_proxy *proxy) { policy_.OnAskrun(proxy->Node()); }
  void HandleDisconnect(client_proxy *proxy) {
    proxy->SendDisconnect();
    name2proxy_.erase(proxy->Node());
  }

  void Stop() { running_ = false; }
};

} // namespace gsched
