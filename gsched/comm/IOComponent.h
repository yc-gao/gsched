#pragma once

#include <functional>
#include <memory>

#include "CommPlugin.h"
#include "gsched/component/Component.h"

namespace gsched {

class SchedulerClient;
class IOComponent : public Component {
  std::unique_ptr<CommPlugin> comm_;


public:
  void Init(SchedulerClient *sche, std::function<void()> cb);
  void Stop() { comm_->Stop(); }
};

} // namespace gsched
