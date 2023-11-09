#pragma once
#include <functional>
#include <memory>
#include <system_error>
#include <vector>

#include <asio.hpp>

#include "AsyncIO.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class ServerProxy : public SchedulerProxy<Protocol, ServerProxy<Protocol>>,
                    public std::enable_shared_from_this<ServerProxy<Protocol>> {
  using self_type = ServerProxy<Protocol>;
  using proxy_type = SchedulerProxy<Protocol, self_type>;
  using pointer_type = std::shared_ptr<self_type>;

  asio::io_context &ctx_;
  typename Protocol::socket socket_;
  typename Protocol::endpoint endpoint_;
  std::string identity_;

  ServerProxy(asio::io_context &ctx, typename Protocol::endpoint endpoint,
              std::string identity)
      : ctx_(ctx), socket_(ctx_), endpoint_(std::move(endpoint)),
        identity_(std::move(identity)), proxy_type(socket_) {}

public:
  void Start() {
    socket_.async_connect(
        endpoint_, [this, self = RefSelf()](const asio::error_code &error) {
          if (error) {
            this->DispatchFailure(error);
          } else {
            this->SendFire(Packet::FirePacket::create_identity(identity_));
            this->SendConnect();
            this->RecvLoop();
          }
        });
  }
  void Shutdown() { this->SendDisconnect(); }

  pointer_type RefSelf() override { return this->shared_from_this(); }
  static pointer_type Create(asio::io_context &ctx,
                             typename Protocol::endpoint endpoint,
                             std::string identity) {
    return pointer_type(
        new ServerProxy(ctx, std::move(endpoint), std::move(identity)));
  }
};

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;

  asio::io_context ctx_;

  std::string scheduler_;
  std::string identity_;
  std::unique_ptr<Component> comp_;

  std::shared_ptr<ServerProxy<Protocol>> proxy_;

  bool shutdown_{false};

public:
  SchedulerClient(const std::string &scheduler, const std::string &identity,
                  const std::string &params, const std::string &connections)
      : scheduler_(scheduler), identity_(identity),
        comp_(ComponentRegistry::Instance().GetComponent(identity_, params)) {
    CHECK(comp_) << "undefined component: " << identity_;
    comp_->AsyncComInit(&ctx_, connections);
  }

  void Start() {
    proxy_ = ServerProxy<Protocol>::Create(ctx_, scheduler_, identity_);
    proxy_->OnConnect([this]() { HandleConnect(); });
    proxy_->OnAskRun([this]() { HandleAskRun(); });
    proxy_->Start();
  }

  void HandleConnect() { proxy_->SendAskRun(); }
  void HandleAskRun() {
    comp_->RunOnce();
    if (!shutdown_) {
      proxy_->SendAskRun();
    }
  }

  void Shutdown() {
    shutdown_ = true;
    if (proxy_) {
      proxy_->Shutdown();
    }
    comp_->Shutdown();
  }
  void Run() {
    comp_->Start();
    Start();
    ctx_.run();
  }
};

} // namespace gsched
