#pragma once

#include <functional>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "gsched/AppConfig.h"
#include "gsched/logging.h"

namespace gsched {

class CommPlugin {
  using Protocol = asio::local::stream_protocol;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

public:
  CommPlugin(asio::io_context &ctx, NodeConfig node_cfg,
             std::vector<ConnConfig> conns_cfg, std::function<void()> cb)
      : ctx_(ctx), acceptor_(ctx_) {
    DoAccept();
  }

  void DoAccept(int count = 0) {
    acceptor_.async_accept(
        [this, count](const asio::error_code &ec, Protocol::socket sock) {
          GSCHED_CHECK(!ec);
        });
  }
};

} // namespace gsched
