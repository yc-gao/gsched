#pragma once

#include <functional>

#include "gsched/component/Component.h"

namespace gsched {

class SchedulerClient;
class IOComponent : public Component {

public:
  void Init(SchedulerClient *sche, std::function<void()> cb);
};

} // namespace gsched
