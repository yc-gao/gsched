#pragma once
#include <functional>
#include <memory>
#include <vector>

#include <asio.hpp>

#include "EventLoop.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class ServerProxy : public EventLoop<Protocol>,
                    public std::enable_shared_from_this<ServerProxy<Protocol>> {
  using Pointer = std::shared_ptr<ServerProxy>;

  asio::io_context &ctx_;
  typename Protocol::endpoint endpoint_;

  std::function<void(Pointer)> failure_cb_;
  std::function<void(Pointer)> connect_cb_;
  std::function<void(Pointer)> askrun_cb_;
  std::function<void(Pointer)> disconnect_cb_;

  std::string identity_;

public:
  ServerProxy(asio::io_context &ctx,
              const typename Protocol::endpoint &endpoint, std::string identity)
      : ctx_(ctx), endpoint_(endpoint),
        EventLoop<Protocol>(ctx_, typename Protocol::socket(ctx_)),
        identity_(std::move(identity)) {}

  void Start() {
    this->Socket().async_connect(
        endpoint_,
        [this, self = this->shared_from_this()](const asio::error_code &error) {
          if (error) {
            LOG(WARNING) << "connect failed, msg: " << error.message();
            this->OnFailure();
          } else {
            Packet::make_fire(EventLoop<Protocol>::Buffer(),
                              Packet::FireType::IDENTITY, identity_);
            this->SendPacket(
                EventLoop<Protocol>::Socket(), EventLoop<Protocol>::Buffer(),
                [this, self = this->shared_from_this()]() {
                  this->SendConnect(
                      this->Buffer(),
                      [this, self = this->shared_from_this()]() {
                        this->MainLoop();
                      },
                      [this, self = this->shared_from_this()]() {
                        LOG(WARNING) << "connect failed";
                        this->OnFailure();
                      });
                },
                [this, self = this->shared_from_this()]() {
                  LOG(WARNING) << "fire identity failed";
                  this->OnFailure();
                });
          }
        });
  }

  void OnFailure(std::function<void(Pointer)> func) {
    failure_cb_ = std::move(func);
  }
  void OnFailure() override {
    if (failure_cb_) {
      failure_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::OnFailure();
  }

  void OnConnect(std::function<void(Pointer)> func) {
    connect_cb_ = std::move(func);
  }
  void OnConnect(std::size_t size, const void *buf) override {
    if (connect_cb_) {
      connect_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::MainLoop();
  }

  void OnAskRun(std::function<void(Pointer)> func) {
    askrun_cb_ = std::move(func);
  }
  void OnAskRun(std::size_t size, const void *buf) override {
    if (askrun_cb_) {
      askrun_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::OnAskRun(size, buf);
  }

  void OnDisconnect(std::function<void(Pointer)> func) {
    disconnect_cb_ = std::move(func);
  }
  void OnDisconnect(std::size_t size, const void *buf) override {
    if (disconnect_cb_) {
      disconnect_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::OnDisconnect(size, buf);
  }

  std::shared_ptr<EventLoop<Protocol>> RefSelf() override {
    return this->shared_from_this();
  }
  static Pointer Create(asio::io_context &ctx,
                        const typename Protocol::endpoint &endpoint,
                        std::string identity) {
    return Pointer(new ServerProxy(ctx, endpoint, std::move(identity)));
  }
};

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;

  asio::io_context ctx_;

  std::string scheduler_;
  std::string identity_;
  Component *comp_;

  std::shared_ptr<ServerProxy<Protocol>> proxy_;
  bool shutdown_{false};

public:
  SchedulerClient(const std::string &scheduler, const std::string &identity)
      : scheduler_(scheduler), identity_(identity),
        comp_(ComponentFactory::Instance().GetComponent(identity_)) {
    CHECK(comp_) << "undefined component: " << identity_;
    Start();
  }

  void Start() {
    proxy_ = ServerProxy<Protocol>::Create(ctx_, scheduler_, identity_);
    proxy_->OnFailure([this](auto proxy) { HandleFailure(std::move(proxy)); });
    proxy_->OnConnect([this](auto proxy) { HandleConnect(std::move(proxy)); });
    proxy_->OnAskRun([this](auto proxy) { HandleAskRun(std::move(proxy)); });
    proxy_->OnDisconnect(
        [this](auto proxy) { HandleDisconnect(std::move(proxy)); });
    proxy_->Start();
  }

  void HandleFailure(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    LOG(WARNING) << "server " << scheduler_
                 << " disconnect on failure, retry...";
    Start();
  }
  void HandleConnect(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    LOG(INFO) << "server " << scheduler_ << " connect";
  }
  void HandleAskRun(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    comp_->RunOnce();
  }
  void HandleDisconnect(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    LOG(INFO) << "server " << scheduler_ << " disconnect";
  }

  void Shutdown() {
    shutdown_ = true;
    proxy_->SendDisconnect(
        []() {}, []() { LOG(WARNING) << "send disconnect packet failed"; });
  }
  void Run() {
    ctx_.run();
    LOG(INFO) << "node " << identity_ << " shutdown success";
  }
};

} // namespace gsched
