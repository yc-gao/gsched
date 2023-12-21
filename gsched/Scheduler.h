#pragma once

#include "boost/asio/io_context.hpp"

namespace gsched {

class Scheduler {
  boost::asio::io_context &ctx_;

public:
  Scheduler(boost::asio::io_context &ctx) : ctx_(ctx) {}

  void Stop() {}
};

} // namespace gsched
