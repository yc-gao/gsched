#pragma once

#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "gsched/AppConfig.h"
#include "gsched/comm/Proxy.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class CommPlugin {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = comm_detail::BaseProxy<Protocol>;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  const NodeConfig node_cfg_;
  const std::vector<ConnConfig> conns_cfg_;

  bool running_{true};

  std::vector<std::string> inodes_;
  std::vector<std::string> onodes_;

  std::unordered_map<std::string, std::shared_ptr<proxy_type>> node2proxy_;

  void Init() {
    std::set<std::string> inodes;
    std::set<std::string> onodes;
    for (auto &conn : conns_cfg_) {
      if (conn.src == node_cfg_.name) {
        onodes.insert(conn.dst.begin(), conn.dst.end());
      }
      if (conn.dst.count(node_cfg_.name)) {
        inodes.insert(conn.src);
      }
    }
    inodes_.insert(inodes_.end(), inodes.begin(), inodes.end());
    onodes_.insert(onodes_.end(), onodes.begin(), onodes.end());
  }

  void DoAccept(std::function<void()> cb, int count = 0) {
    if (count >= inodes_.size()) {
      return;
    }
    acceptor_.async_accept([this, cb = std::move(cb),
                            count](const asio::error_code &ec,
                                   Protocol::socket sock) {
      GSCHED_CHECK(!ec);
      auto proxy = proxy_type::Create(std::move(sock));
      proxy->OnConnect([this, proxy = proxy.get(), cb]() {
        proxy->SendConnect();

        node2proxy_.emplace(proxy->Node(), proxy->shared_from_this());
        if (node2proxy_.size() == inodes_.size() + onodes_.size()) {
          cb();
        }
        return true;
      });
      proxy->OnDisconnect([proxy = proxy.get()]() { proxy->SendDisconnect(); });
      proxy->StartRecv();
      DoAccept(std::move(cb), count + 1);
    });
  }

  void DoConnect(std::function<void()> cb, int cur = 0, int retry = 10) {
    if (cur >= onodes_.size()) {
      return;
    }
    GSCHED_CHECK(retry);
    auto proxy = proxy_type::Create(ctx_);
    proxy->Socket().async_connect(
        std::string(GSCHED_PREFIX) + "/" + onodes_[cur] + ".sock",
        [this, node = onodes_[cur], proxy, cb = std::move(cb), cur,
         retry](const asio::error_code &ec) {
          if (!ec) {
            proxy->Node(node);
            proxy->SendNode();
            proxy->SendConnect();
            proxy->OnConnect([this, proxy = proxy.get(), cb]() {
              node2proxy_.emplace(proxy->Node(), proxy->shared_from_this());
              if (node2proxy_.size() == inodes_.size() + onodes_.size()) {
                cb();
              }
              return false;
            });
            proxy->StartRecv();
            DoConnect(std::move(cb), cur + 1);
          } else {
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait([this, cb = std::move(cb), cur,
                               retry](const asio::error_code &ec) {
              GSCHED_CHECK(!ec);
              DoConnect(std::move(cb), cur, retry - 1);
            });
          }
        });
  }

public:
  CommPlugin(asio::io_context &ctx, NodeConfig node_cfg,
             std::vector<ConnConfig> conns_cfg, std::function<void()> cb)
      : ctx_(ctx), acceptor_(ctx_, std::string(GSCHED_PREFIX) + "/" +
                                       node_cfg.name + ".sock"),
        timer_(ctx_), node_cfg_(std::move(node_cfg)),
        conns_cfg_(std::move(conns_cfg)) {
    Init();
    DoAccept(cb);
    DoConnect(cb);
  }

  void Stop() { running_ = false; }
};

} // namespace gsched
