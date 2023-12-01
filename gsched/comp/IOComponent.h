#pragma once
#include <functional>
#include <memory>
#include <system_error>

#include "AsyncComPlugin.h"
#include "Component.h"
#include "gsched/scheduler/scheduler.h"

namespace gsched {

class IOComponent : public Component {
  std::unique_ptr<AsyncComPlugin> com_;

public:
  void Init(SchedulerClient *sche) override {
    Component::Init(sche);
    com_ =
        std::make_unique<AsyncComPlugin>(sche->GetNode(), sche->GetNodeConfig(),
                                         sche->GetConnConfig(), sche->GetCtx());
  }
  void Start(std::function<void(const std::error_code &)> cb) override {
    com_->Start(std::move(cb));
  }
  void Shutdown(std::function<void(const std::error_code &)> cb) override {
    com_->Shutdown(std::move(cb));
  }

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
