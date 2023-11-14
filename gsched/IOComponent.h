#pragma once
#include <memory>

#include "AsyncComPlugin.h"
#include "Component.h"
#include "SchedulerClient.h"

namespace gsched {

class IOComponent : public Component {
  std::unique_ptr<AsyncComPlugin> com_;

public:
  virtual void Init(SchedulerClient *sche) {
    com_ = std::make_unique<AsyncComPlugin>(sche->GetCtx(), sche->GetIdentity(),
                                            sche->GetNodeConfig(),
                                            sche->GetConnConfig());
  }
  void Start() { com_->Start(); }
  void Shutdown() { com_->Shutdown(); }

  gsl::span<char> Fetch(const std::string &channel) {
    return com_->Fetch(channel);
  }
  void Consume(const std::string &channel_name) { com_->Consume(channel_name); }

  gsl::span<char> Prepare(const std::string &channel_name, std::size_t size) {
    return com_->Prepare(channel_name, size);
  }
  void Commit(const std::string &channel) { com_->Commit(channel); }
};

} // namespace gsched
