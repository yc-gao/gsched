#pragma once

#include <functional>
#include <memory>

#include "ChannelBuffer.h"
#include "CommPlugin.h"
#include "gsched/component/Component.h"

namespace gsched {

class SchedulerClient;
class IOComponent : public Component {
  std::unique_ptr<CommPlugin> comm_;

public:
  void Init(SchedulerClient *sche, std::function<void()> cb);
  void Stop() { comm_->Stop(); }

  auto Fetch(const std::string &channel) { return comm_->Fetch(channel); }
  auto Prepare(const std::string &channel, std::size_t size) {
    return comm_->Prepare(channel, size);
  }
  template <typename T> auto Commit(const std::string &channel, T &&slice) {
    return comm_->Commit(channel, std::forward<T>(slice));
  }
};

} // namespace gsched
