#pragma once

#include <vector>

#include "boost/asio/io_context.hpp"
#include "boost/asio/local/stream_protocol.hpp"

#include "AppConfig.h"
#include "common.h"
#include "logging.h"

namespace gsched {

class SchedulerPolicy {
  boost::asio::io_context &ctx_;
  AppConfig cfg_;

public:
  SchedulerPolicy(boost::asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)) {}

  void Stop() {}
};

class Scheduler {
  using Protocol = boost::asio::local::stream_protocol;

  boost::asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  AppConfig cfg_;
  SchedulerPolicy policy_;

public:
  Scheduler(boost::asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH), cfg_(std::move(cfg)),
        policy_(ctx_, cfg_) {}

  void Stop() { policy_.Stop(); }
};

class SchedulerClient {
  using Protocol = boost::asio::local::stream_protocol;

  boost::asio::io_context &ctx_;

  NodeConfig node_cfg_;
  std::vector<ConnConfig> conns_cfg_;

public:
  SchedulerClient(boost::asio::io_context &ctx, NodeConfig node_cfg,
                  std::vector<ConnConfig> conns_cfg)
      : ctx_(ctx), node_cfg_(std::move(node_cfg)),
        conns_cfg_(std::move(conns_cfg)) {}
};

} // namespace gsched
