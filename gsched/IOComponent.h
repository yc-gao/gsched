#pragma once
#include <memory>

#include "Component.h"
#include "SchedulerClient.h"

namespace gsched {

class AsyncComPlugin {
public:
  AsyncComPlugin(asio::io_context &ctx, std::string identity,
                 NodeConfig::Entry node_cfg, ConnConfig conn_cfg) {}
  void Start() {}
  void Shutdown() {}
};

class IOComponent : public Component {
  std::unique_ptr<AsyncComPlugin> com_;

public:
  virtual void Init(SchedulerClient *sche) {
    com_ = std::make_unique<AsyncComPlugin>(sche->GetCtx(), sche->GetIdentity(),
                                            sche->GetNodeConfig(),
                                            sche->GetConnConfig());
  }
  virtual void Start() { com_->Start(); }
  virtual void Shutdown() { com_->Shutdown(); }
};

} // namespace gsched
