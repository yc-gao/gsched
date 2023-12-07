#pragma once

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "gsched/AppConfig.h"
#include "gsched/common.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  bool running_{true};

public:
  // TODO:
  SchedulerServer(asio::io_context &ctx, gsched::AppConfig cfg)
      : ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH) {}

  void Stop() { running_ = false; }
};

} // namespace gsched
