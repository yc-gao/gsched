#pragma once

#include "gsched/component/Component.h"
#include <functional>

namespace gsched {

class SchedulerClient;
class IOComponent : public Component {
public:
  void Init(SchedulerClient *sche, std::function<void()> cb);
};

} // namespace gsched
