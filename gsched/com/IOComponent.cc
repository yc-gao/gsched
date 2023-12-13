#include "IOComponent.h"

#include "ComPlugin.h"
#include "gsched/scheduler/SchedulerClient.h"

namespace gsched {

void IOComponent::Init(SchedulerClient *sche, std::function<void()> cb) {
  comm_ = std::make_unique<ComPlugin>(sche->GetCtx(), sche->GetNodeConfig(),
                                       sche->GetConns(), std::move(cb));
}

} // namespace gsched
