#pragma once
#include <functional>
#include <memory>

#include <asio.hpp>
#include <gsl/span>

#include "gsched/Component.h"
#include "gsched/logging.h"

namespace gsched {

namespace {

template <typename Protocol>
class ComConn : public std::enable_shared_from_this<ComConn<Protocol>> {
  using pointer_type = std::shared_ptr<ComConn<Protocol>>;

  asio::io_context *ctx_;
  typename Protocol::socket sock_;

  ComConn(asio::io_context *ctx, typename Protocol::socket sock)
      : ctx_(ctx), sock_(std::move(sock)) {}

public:
  void Start() {}

  static pointer_type Create(asio::io_context *ctx,
                             typename Protocol::socket sock) {
    return std::make_shared<ComConn>(ctx, std::move(sock));
  }
};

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
      if (!error) {
        LOG(WARNING) << "accept error, msg: " << error.message();
      } else {
        auto conn = ComConn<Protocol>::Create(ctx_, std::move(peer));
        conn->Start();
      }
      Start();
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
