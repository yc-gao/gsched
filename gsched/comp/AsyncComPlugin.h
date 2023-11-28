#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <asio.hpp>
#include <gsl/span>

#include "ChannelStorage.h"
#include "EndpointProxy.h"
#include "gsched/common.h"
#include "gsched/config/config.h"

namespace gsched {

class AsyncComPlugin {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = EndpointProxy<Protocol>;

  const std::string node_;
  const NodeConfig::Entry node_cfg_;
  const ConnConfig conn_cfg_;

  const std::vector<std::string> inodes_;
  const std::vector<std::string> onodes_;
  const std::unordered_map<std::string, std::set<std::string>>
      channel2nodes_; // for output only

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  ChannelStorage storage_;
  std::unordered_map<std::string, std::shared_ptr<proxy_type>> node2proxy_;

  auto GetInputNode() {
    std::unordered_set<std::string> tmp;
    for (auto &&entry : conn_cfg_.conns) {
      if (entry.dst.count(node_)) {
        tmp.insert(entry.src);
      }
    }

    std::vector<std::string> nodes(tmp.begin(), tmp.end());
    return nodes;
  }
  auto GetOutputNode() {
    std::unordered_set<std::string> tmp;
    for (auto &&entry : conn_cfg_.conns) {
      if (entry.src == node_) {
        tmp.insert(entry.dst.begin(), entry.dst.end());
      }
    }
    std::vector<std::string> nodes(tmp.begin(), tmp.end());
    return nodes;
  }
  // for output channel only
  auto GetChannel2Nodes() {
    std::unordered_map<std::string, std::set<std::string>> tmp;
    for (auto &&entry : conn_cfg_.conns) {
      if (entry.src == node_) {
        tmp[entry.channel].insert(entry.dst.begin(), entry.dst.end());
      }
    }
    return tmp;
  }

public:
  AsyncComPlugin(std::string node, NodeConfig::Entry node_cfg,
                 ConnConfig conn_cfg, asio::io_context &ctx)
      : node_(std::move(node)), node_cfg_(std::move(node_cfg)),
        conn_cfg_(std::move(conn_cfg)), inodes_(GetInputNode()),
        onodes_(GetOutputNode()), channel2nodes_(GetChannel2Nodes()), ctx_(ctx),
        acceptor_(ctx_, GSCHED_PREFIX "/" + node_ + ".sock"), timer_(ctx_) {}

  void StartAccept();
  // TODO: fix retry
  void StartConnect(std::function<void(const std::error_code &)> cb,
                    int cur = 0, int retry = 100);

  void Start(std::function<void(const std::error_code &)> cb);
  void Shutdown(std::function<void(const std::error_code &)> cb);

  gsl::span<char> Fetch(const std::string &channel) {
    return storage_.Buffer(channel).front();
  }
  void Consume(const std::string &channel) { storage_.Buffer(channel).clear(); }

  gsl::span<char> Prepare(const std::string &channel, std::size_t size) {
    return storage_.Buffer(channel).front(size);
  }
  void Commit(const std::string &channel) {
    auto &&buf = storage_.Buffer(channel);
    if (buf.back_count()) {
      GSCHED_LOG(ERROR) << "commit " << channel << " failed, msg: "
                        << "no slot to store packet";
      return;
    }
    buf.flip();
    buf.clear();
    for (auto &&dst : onodes_) {
      auto iter = node2proxy_.find(dst);
      if (iter == node2proxy_.end()) {
        GSCHED_LOG(ERROR) << "AsyncComPlugin connection to " << dst
                          << " not established";
      } else {
        buf.back_ref();
        iter->second->Send(
            channel, buf.back(),
            [&buf](const std::error_code &ec) { buf.back_unref(); });
      }
    }
  }
};

} // namespace gsched
