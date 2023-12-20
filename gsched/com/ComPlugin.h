#pragma once

#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "ChannelBuffer.h"
#include "Proxy.h"
#include "gsched/AppConfig.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class ComPlugin {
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

  std::unordered_map<std::string, std::set<std::string>> channel2nodes_;
  std::unordered_map<std::string, ChannelBuffer> channel2buffer_;
  std::unordered_map<std::string, std::shared_ptr<proxy_type>> node2proxy_;

  void Init() {
    std::set<std::string> inodes;
    std::set<std::string> onodes;
    for (auto &conn : conns_cfg_) {
      if (conn.src == node_cfg_.name) {
        onodes.insert(conn.dst.begin(), conn.dst.end());
        channel2nodes_.emplace(conn.channel, conn.dst);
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
  ComPlugin(asio::io_context &ctx, NodeConfig node_cfg,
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
  template <typename F> void Sync(F &&cb) {
    if (onodes_.empty()) {
      std::forward<F>(cb)();
    } else {
      auto beg = onodes_.begin(), end = onodes_.end();
      Promise<> p = node2proxy_.at(*beg)->Sync();
      while (++beg != end) {
        auto tmp = node2proxy_.at(*beg)->Sync();
        if (p.Rejected() && tmp.Rejected()) {
          p.Resolve();
        } else {
          p = p.Then(tmp);
        }
      }
      if (p.Resolved()) {
        std::forward<F>(cb)();
      } else {
        p.Then([cb = std::forward<F>(cb)]() mutable { std::forward<F>(cb)(); });
      }
    }
  }

  ChannelBuffer::Slice Fetch(const std::string &channel) {
    auto &buf = channel2buffer_[channel];
    if (buf) {
      return buf.data(true);
    }
    return {};
  }
  ChannelBuffer::Slice Prepare(const std::string &channel, std::size_t size) {
    return channel2buffer_[channel].prepare(size);
  }
  void Commit(const std::string &channel, ChannelBuffer::Slice slice) {
    auto &buf = channel2buffer_[channel];
    buf.commit(std::move(slice));
    auto tmp = buf.data(true);
    for (auto &node : channel2nodes_[channel]) {
      node2proxy_.at(node)->SendData(channel, tmp);
    }
  }

  void Stop() {
    running_ = false;
    Sync([this]() {
      for (auto &&node : onodes_) {
        node2proxy_.at(node)->SendDisconnect();
        node2proxy_.erase(node);
      }
    });
  }
};

} // namespace gsched
