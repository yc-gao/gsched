#pragma once

#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "Buffer.h"
#include "gsched/AppConfig.h"
#include "gsched/comm/Proxy.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class CommPlugin {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = comm_detail::BaseProxy<Protocol>;
  using channel_buffer = comm_detail::Buffer;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  const NodeConfig node_cfg_;
  const std::vector<ConnConfig> conns_cfg_;

  bool running_{true};

  std::vector<std::string> inodes_;
  std::vector<std::string> onodes_;

  std::unordered_map<std::string, channel_buffer> channel2buffer_;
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

  void DoAccept(std::function<void()> cb, int count = 0);
  void DoConnect(std::function<void()> cb, int cur = 0, int retry = 10);

public:
  CommPlugin(asio::io_context &ctx, NodeConfig node_cfg,
             std::vector<ConnConfig> conns_cfg, std::function<void()> cb)
      : ctx_(ctx), acceptor_(ctx_, std::string(GSCHED_PREFIX) + "/" +
                                       node_cfg.name + ".sock"),
        timer_(ctx_), node_cfg_(std::move(node_cfg)),
        conns_cfg_(std::move(conns_cfg)) {
    Init();
    if (node2proxy_.size() == inodes_.size() + onodes_.size()) {
      cb();
    } else {
      DoAccept(cb);
      DoConnect(cb);
    }
  }

  void Stop() { running_ = false; }
};

} // namespace gsched
