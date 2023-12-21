#pragma once

#include "boost/asio/io_context.hpp"
#include "boost/asio/local/stream_protocol.hpp"

#include "AppConfig.h"
#include "common.h"
#include "logging.h"

namespace gsched {

class Scheduler {
  using Protocol = boost::asio::local::stream_protocol;

  boost::asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  gsched::AppConfig cfg_;

public:
  Scheduler(boost::asio::io_context &ctx, gsched::AppConfig cfg)
      : ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH), cfg_(std::move(cfg)) {
    DoAccept();
  }

  void DoAccept(int count = 0) {
    if (count >= cfg_.nodes.size()) {
      return;
    }
    acceptor_.async_accept(
        [](const boost::system::error_code &ec, Protocol::socket peer) {
          GSCHED_CHECK(!ec) << "accept error: " << ec.message();
        });
  }

  void Stop() {}
};

} // namespace gsched
