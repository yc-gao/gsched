#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <unordered_map>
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

  std::string node_;
  NodeConfig::Entry node_cfg_;
  ConnConfig conn_cfg_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  ChannelStorage storage_;
  std::unordered_map<std::string, std::shared_ptr<proxy_type>> endpoint2proxy_;

public:
  AsyncComPlugin(std::string node, NodeConfig::Entry node_cfg,
                 ConnConfig conn_cfg, asio::io_context &ctx)
      : node_(std::move(node)), node_cfg_(std::move(node_cfg)),
        conn_cfg_(std::move(conn_cfg)), ctx_(ctx),
        acceptor_(ctx_, GSCHED_PREFIX "/" + node_ + ".sock"), timer_(ctx_) {}

  void StartAccept();
  void StartConnect();

  void Start(std::function<void(std::error_code)> cb);
  void Shutdown(std::function<void(std::error_code)> cb);

  gsl::span<char> Fetch(const std::string &channel) {
    return storage_.Buffer(channel).front();
  }
  void Consume(const std::string &channel) { storage_.Buffer(channel).clear(); }

  gsl::span<char> Prepare(const std::string &channel, std::size_t size) {
    return storage_.Buffer(channel).front(size);
  }
  void Commit(const std::string &channel);
};

} // namespace gsched
