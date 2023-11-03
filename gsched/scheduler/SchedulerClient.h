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
  using eventloop = EventLoop<Protocol>;
  using pointer = std::shared_ptr<ServerProxy>;

  asio::io_context &ctx_;
  typename Protocol::socket socket_;
  typename Protocol::endpoint endpoint_;
  std::string identity_;

  std::array<std::function<void(pointer)>, Packet::PacketType::COUNT> cb_;

  ServerProxy(asio::io_context &ctx, typename Protocol::endpoint endpoint,
              std::string identity)
      : ctx_(ctx), socket_(ctx_), endpoint_(std::move(endpoint)),
        identity_(std::move(identity)), eventloop(ctx_, socket_) {}

public:
  void OnFailure(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::NONE] = std::move(func);
  }
  void OnFailure() {
    if (cb_[Packet::PacketType::NONE]) {
      cb_[Packet::PacketType::NONE](this->shared_from_this());
    }
    eventloop::OnFailure();
  }

  void OnFire(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::FIRE] = std::move(func);
  }
  void OnFire(std::size_t size, const void *buf) {
    if (cb_[Packet::PacketType::FIRE]) {
      cb_[Packet::PacketType::FIRE](this->shared_from_this());
    }
    eventloop::OnFire(size, buf);
  }

  void OnConnect(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::CONNECT] = std::move(func);
  }
  void OnConnect(std::size_t size, const void *buf) {
    if (cb_[Packet::PacketType::CONNECT]) {
      cb_[Packet::PacketType::CONNECT](this->shared_from_this());
    }
    eventloop::OnConnect(size, buf);
  }

  void OnAskRun(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::ASKRUN] = std::move(func);
  }
  void OnAskRun(std::size_t size, const void *buf) {
    if (cb_[Packet::PacketType::ASKRUN]) {
      cb_[Packet::PacketType::ASKRUN](this->shared_from_this());
    }
    eventloop::OnAskRun(size, buf);
  }

  void OnDisconnect(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::DISCONNECT] = std::move(func);
  }
  void OnDisconnect(std::size_t size, const void *buf) {
    if (cb_[Packet::PacketType::DISCONNECT]) {
      cb_[Packet::PacketType::DISCONNECT](this->shared_from_this());
    }
    eventloop::OnDisconnect(size, buf);
  }

  std::shared_ptr<eventloop> RefSelf() override {
    return this->shared_from_this();
  }

  void Start() {
    asio::error_code ec;
    socket_.connect(endpoint_, ec);
    if (ec) {
      this->OnFailure();
      return;
    }
    this->SendFire(Packet::FireRequest::FronIdentity(identity_));
    this->SendConnect();
    this->ReadLoop();
  }
  static pointer Create(asio::io_context &ctx,
                        typename Protocol::endpoint endpoint,
                        std::string identity) {
    return pointer(
        new ServerProxy(ctx, std::move(endpoint), std::move(identity)));
  }
};

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;

  asio::io_context ctx_;

  std::string scheduler_;
  std::string identity_;
  Component *comp_;

  std::shared_ptr<ServerProxy<Protocol>> proxy_;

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

  void HandleFailure(std::shared_ptr<ServerProxy<Protocol>> proxy) { Start(); }
  void HandleConnect(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    proxy->SendAskRun();
  }
  void HandleAskRun(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    comp_->RunOnce();
    proxy->SendAskRun();
  }
  void HandleDisconnect(std::shared_ptr<ServerProxy<Protocol>> proxy) {}

  void Shutdown() {
    if (proxy_) {
      proxy_->SendDisconnect();
    }
  }
  void Run() {
    ctx_.run();
    LOG(INFO) << "node " << identity_ << " shutdown success";
  }
};

} // namespace gsched
