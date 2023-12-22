#pragma once

#include "Slice.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include <boost/asio/io_context.hpp>
#include <memory>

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

  Slice Prepare(const std::string &channel, std::size_t size);
  void Commit(const std::string &channel, Slice slice);

  Slice Fetch(const std::string &channel, bool consume = true);
};

} // namespace gsched
