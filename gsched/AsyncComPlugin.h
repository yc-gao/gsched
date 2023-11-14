#pragma once
#include <string>

#include <asio.hpp>
#include <gsl/span>

#include "AppConfig.h"

namespace gsched {

class AsyncComPlugin {
  asio::io_context &ctx_;
  std::string identity_;
  NodeConfig::Entry node_cfg_;
  ConnConfig conn_cfg_;

public:
  AsyncComPlugin(asio::io_context &ctx, std::string identity,
                 NodeConfig::Entry node_cfg, ConnConfig conn_cfg)
      : ctx_(ctx), identity_(std::move(identity)),
        node_cfg_(std::move(node_cfg)), conn_cfg_(std::move(conn_cfg)) {}

  void Start() {}
  void Shutdown() {}

  gsl::span<char> Fetch(const std::string &channel) { return {}; }
  void Consume(const std::string &channel_name) {}

  gsl::span<char> Prepare(const std::string &channel_name, std::size_t size) {
    return {};
  }
  void Commit(const std::string &channel) {}
};

} // namespace gsched
