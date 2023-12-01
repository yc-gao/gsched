#include "Component.h"

#include "gsched/scheduler/scheduler.h"

namespace gsched {

void Component::Init(SchedulerClient *sche) {
  node_ = sche->GetNode();
  cfg_ = sche->GetNodeConfig();
}

ComponentRegistry &ComponentRegistry::Instance() {
  static ComponentRegistry inst;
  return inst;
}

} // namespace gsched
