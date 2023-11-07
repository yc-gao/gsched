#pragma once
#include <memory>

#include <asio.hpp>
#include <gsl/span>

#include "gsched/Component.h"

namespace gsched {

namespace {

class ComPlugin {
  asio::io_context *ctx_;
  Component *comp_;

public:
  ComPlugin(asio::io_context *ctx, Component *comp) : ctx_(ctx), comp_(comp) {}

  void Shutdown() {}
};

} // namespace

class IOComponent : public Component {
  std::unique_ptr<ComPlugin> com_;

public:
  std::type_index TypeIndex() const { return typeid(IOComponent); }

  void AsyncInit(void *ctx) {
    com_ = std::make_unique<ComPlugin>(
        reinterpret_cast<asio::io_context *>(ctx), this);
  }
  virtual void Shutdown() { com_->Shutdown(); }

  virtual void RunOnce() = 0;
};

} // namespace gsched
