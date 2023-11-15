#include "Component.h"

#include "gsched/SchedulerClient.h"

namespace gsched {

void Component::Init(SchedulerClient *sche) {
  identity_ = sche->GetIdentity();
  cfg_ = sche->GetNodeConfig();
}

ComponentRegistry &ComponentRegistry::Instance() {
  static ComponentRegistry inst;
  return inst;
}

} // namespace gsched
