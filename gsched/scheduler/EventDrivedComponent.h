#pragma once
#include <functional>
#include <memory>

#include <asio.hpp>
#include <gsl/span>

#include "gsched/Component.h"

namespace gsched {

namespace {

class ComConn {};

class ComPlugin {
  using Protocol = asio::local::stream_protocol;

  asio::io_context *ctx_;
  Protocol::acceptor acceptor_;

  Component *comp_;

public:
  ComPlugin(asio::io_context *ctx, Component *comp)
      : ctx_(ctx), acceptor_(*ctx_), comp_(comp) {}

  void Start() {
    acceptor_.async_accept(ctx_, [this](const asio::error_code &error,
                                        typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }
    });
  }
  void Shutdown() { acceptor_.cancel(); }
};

} // namespace

class IOComponent : public Component {
  std::unique_ptr<ComPlugin> com_;

public:
  std::type_index TypeIndex() const override { return typeid(IOComponent); }

  void AsyncInit(void *ctx) override {
    com_ = std::make_unique<ComPlugin>(
        reinterpret_cast<asio::io_context *>(ctx), this);
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }

  void OnPacket(std::string channel,
                std::function<void(gsl::span<char> packet)> func) {}
};

} // namespace gsched
