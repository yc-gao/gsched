#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <asio.hpp>
#include <gsl/span>

#include "AsyncIO.h"
#include "ChannelStorage.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {
class ComPlugin {
  using Protocol = asio::local::stream_protocol;

  Component *comp_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  ChannelStorage &storage_;
  std::unordered_map<std::string, ConnectionConfig> connections_;

public:
  ComPlugin(Component *comp, asio::io_context &ctx, ChannelStorage &storage,
            const std::string &conn)
      : comp_(comp), ctx_(ctx),
        acceptor_(ctx_, GSOCK_PREFIX "/" + comp_->Identity() + ".sock"),
        timer_(ctx_), storage_(storage),
        connections_(
            CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
                conn)) {}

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
