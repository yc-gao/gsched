#pragma once

#include <memory>

#include "ChannelBuffer.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"

#include "boost/asio/io_context.hpp"

namespace gsched {

class IOComponent : public Component {
  class ComImpl;
  std::unique_ptr<ComImpl> impl_;

public:
  IOComponent();
  ~IOComponent();

  void Init(boost::asio::io_context &, NodeConfig, std::vector<ConnConfig>,
            std::function<void()>);
  void Stop();
  void Sync(std::function<void()>);

  com::Slice Prepare(const std::string &channel, std::size_t size);
  void Commit(const std::string &channel, com::Slice slice);

  com::Slice Fetch(const std::string &channel, bool consume = true);
};

} // namespace gsched
