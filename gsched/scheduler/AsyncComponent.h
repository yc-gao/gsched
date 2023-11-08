#pragma once
#include <functional>
#include <memory>

#include <asio.hpp>
#include <gsl/span>

#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class ComponentComPlugin {
  using Protocol = asio::local::stream_protocol;

  asio::io_context *ctx_;
  Protocol::acceptor acceptor_;

  Component *comp_;
  std::unordered_map<std::string, ConnectionConfig> connections_;

public:
  ComponentComPlugin(asio::io_context *ctx, Component *comp,
                     const std::string &connections)
      : ctx_(ctx),
        acceptor_(*ctx_, GSOCK_PREFIX "/" + comp->Identity() + ".sock"),
        comp_(comp),
        connections_(
            CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
                connections)) {}

  bool OnPacket(std::string identity, std::size_t len, const void *buf) {
    return true;
  }

  void Start() {}
  void Shutdown() {}
};

class AsyncComponent : public Component {
  std::unique_ptr<ComponentComPlugin> com_;

public:
  using Component::Component;

  void AsyncComInit(void *ctx, const std::string &connections) override {
    com_ = std::make_unique<ComponentComPlugin>(
        reinterpret_cast<asio::io_context *>(ctx), this, connections);
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }
};

} // namespace gsched
