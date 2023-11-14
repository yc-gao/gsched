#pragma once
#include "Component.h"
#include <memory>

namespace gsched {

class AsyncComPlugin {
public:
  void Start() {}
  void Shutdown() {}
};

class IOComponent : public Component {
  std::unique_ptr<AsyncComPlugin> com_;

public:
  virtual void Init(SchedulerClient *sche) {
    com_ = std::make_unique<AsyncComPlugin>();
  }
  virtual void Start() { com_->Start(); }
  virtual void Shutdown() { com_->Shutdown(); }
};

} // namespace gsched
