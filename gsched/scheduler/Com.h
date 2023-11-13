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
  ChannelStorage &storage_;
  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;
  std::unordered_map<std::string, ConnectionConfig> connections_;

public:
  ComPlugin(Component *comp, ChannelStorage &storage, asio::io_context &ctx,
            const std::string &conn)
      : comp_(comp), storage_(storage), ctx_(ctx),
        acceptor_(ctx_, GSOCK_PREFIX "/" + comp_->Identity() + ".sock"),
        timer_(ctx_),
        connections_(
            CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
                conn)) {}

  void Start() {}
  void Shutdown() {}

  void SendChannel(const std::string &channel_name) {}
};

} // namespace gsched
