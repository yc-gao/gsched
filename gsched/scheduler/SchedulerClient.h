#pragma once
#include <functional>
#include <memory>
#include <vector>

#include <asio.hpp>

#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class ServerProxy : public std::enable_shared_from_this<ServerProxy<Protocol>> {
  using Pointer = std::shared_ptr<ServerProxy>;

  asio::io_context &ctx_;
  typename Protocol::socket socket_;
  typename Protocol::endpoint endpoint_;

  std::function<void(Pointer)> failure_callback_;
  std::function<void(Pointer)> conn_callback_;
  std::function<void(Pointer)> askrun_callback_;
  std::function<void(Pointer)> disconn_callback_;

  std::string identity_;
  std::vector<char> buf_;

  template <typename F>
  void SendPacket(std::size_t size, const void *buf, F &&cb) {
    asio::async_write(
        socket_, asio::buffer(buf, size), asio::transfer_exactly(size),
        [this, size, self = this->shared_from_this(), cb = std::forward<F>(cb)](
            const asio::error_code &error, std::size_t bytes_transferred) {
          if (error || bytes_transferred != size) {
            LOG(WARNING) << "send packet error: " << error.message();
            OnFailure();
          } else {
            cb();
          }
        });
  }

  template <typename F> void RecvPacket(F &&cb) {
    buf_.resize(sizeof(Packet::Header));
    asio::async_read(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this(), cb = std::forward<F>(cb)](
            const asio::error_code &error, std::size_t bytes_transferred) {
          if (error || bytes_transferred != buf_.size()) {
            LOG(WARNING) << "recv header error, msg: " << error.message();
            OnFailure();
          } else {
            Packet::Header header =
                *reinterpret_cast<Packet::Header *>(buf_.data());
            buf_.resize(header.size);
            asio::async_read(
                socket_, asio::buffer(buf_),
                asio::transfer_exactly(buf_.size()),
                [this, header, self = this->shared_from_this(),
                 cb = std::move(cb)](const asio::error_code &error,
                                     std::size_t bytes_transferred) {
                  if (error || bytes_transferred != buf_.size()) {
                    LOG(WARNING) << "recv body error, msg: " << error.message();
                    OnFailure();
                  } else {
                    cb(header, buf_.data());
                  }
                });
          }
        });
  }

public:
  ServerProxy(asio::io_context &ctx,
              const typename Protocol::endpoint &endpoint,
              const std::string &identity)
      : ctx_(ctx), socket_(ctx_), endpoint_(endpoint), identity_(identity) {}

  void Start() {
    socket_.async_connect(endpoint_, [this, self = this->shared_from_this()](
                                         const asio::error_code &error) {
      if (error) {
        LOG(WARNING) << "connect failed: " << error.message();
        OnFailure();
      } else {
        DoConnect();
      }
    });
  }

  void DoConnect() {
    Packet::make_fire(buf_, Packet::FireType::NAME, identity_);
    SendPacket(buf_.size(), buf_.data(), [this]() {
      Packet::make_connect(buf_);
      SendPacket(buf_.size(), buf_.data(), [this]() { EventLoop(); });
    });
  }

  void EventLoop() {
    RecvPacket([this](const Packet::Header &header, void *buffer) {
      DispatchPacket(header, buffer);
    });
  }

  void DispatchPacket(const Packet::Header &header, void *buffer) {
    switch (header.type) {
    case Packet::PacketType::CONNECT:
      OnConnect(header.size, buffer);
      break;
    case Packet::PacketType::ASKRUN:
      OnAskRun(header.size, buffer);
      break;
    case Packet::PacketType::DISCONNECT:
      OnDisconnect(header.size, buffer);
      break;
    default:
      LOG(WARNING) << "undefined packet, type: " << header.type;
      break;
    }
  }

  void OnFailure(std::function<void(Pointer)> func) {
    failure_callback_ = std::move(func);
  }
  void OnFailure() {
    if (failure_callback_) {
      failure_callback_(this->shared_from_this());
    }
  }

  void OnConnect(std::function<void(Pointer)> func) {
    conn_callback_ = std::move(func);
  }
  void OnConnect(std::size_t packet_size, void *buf) {
    if (conn_callback_) {
      conn_callback_(this->shared_from_this());
    }
    SendAskRun([this]() { EventLoop(); });
  }

  void OnAskRun(std::function<void(Pointer)> func) {
    askrun_callback_ = std::move(func);
  }
  void OnAskRun(std::size_t packet_size, void *buf) {
    if (askrun_callback_) {
      askrun_callback_(this->shared_from_this());
    }
    SendAskRun([this]() { EventLoop(); });
  }

  void OnDisconnect(std::function<void(Pointer)> func) {
    disconn_callback_ = std::move(func);
  }

  void OnDisconnect(std::size_t packet_size, void *buf) {
    if (disconn_callback_) {
      disconn_callback_(this->shared_from_this());
    }
  }

  void SendAskRun(std::function<void()> func = []() {}) {
    std::size_t size = sizeof(Packet::Header) + sizeof(Packet::AskRunRequest);
    std::unique_ptr<char[]> buf(new char[size]);
    Packet::make_askrun(size, buf.get());
    SendPacket(size, buf.get(),
               [tmp = std::move(buf), cb = std::move(func)]() { cb(); });
  }

  void SendDisconnect(std::function<void()> func = []() {}) {
    std::size_t size =
        sizeof(Packet::Header) + sizeof(Packet::DisconnectRequest);
    std::unique_ptr<char[]> buf(new char[size]);
    Packet::make_disconnect(size, buf.get());
    SendPacket(size, buf.get(),
               [tmp = std::move(buf), cb = std::move(func)]() { cb(); });
  }

  static Pointer Create(asio::io_context &ctx,
                        const typename Protocol::endpoint &endpoint,
                        const std::string &identity) {
    return Pointer(new ServerProxy(ctx, endpoint, identity));
  }
};

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;

  asio::io_context ctx_;

  std::string server_;
  std::string node_;
  Component *comp_;

  std::shared_ptr<ServerProxy<Protocol>> proxy_;
  bool shutdown_{false};

public:
  SchedulerClient(const std::string &server, const std::string &node)
      : server_(server), node_(node),
        comp_(ComponentFactory::Instance().GetComponent(node_)) {
    CHECK(comp_) << "undefined component: " << node_;
    Start();
  }

  void Start() {
    if (!shutdown_) {
      proxy_ = ServerProxy<Protocol>::Create(ctx_, server_, node_);
      proxy_->OnFailure(
          [this](auto proxy) { HandleFailure(std::move(proxy)); });
      proxy_->OnConnect(
          [this](auto proxy) { HandleConnect(std::move(proxy)); });
      proxy_->OnAskRun([this](auto proxy) { HandleAskRun(std::move(proxy)); });
      proxy_->OnDisconnect(
          [this](auto proxy) { HandleDisconnect(std::move(proxy)); });
      proxy_->Start();
    }
  }

  void HandleFailure(std::shared_ptr<ServerProxy<Protocol>> proxy) { Start(); }
  void HandleConnect(std::shared_ptr<ServerProxy<Protocol>> proxy) {}
  void HandleAskRun(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    comp_->RunOnce();
  }
  void HandleDisconnect(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    Start();
  }

  void Shutdown() {
    shutdown_ = true;
    proxy_->SendDisconnect();
  }
  void Run() {
    ctx_.run();
    LOG(INFO) << "node " << node_ << "shutdown success";
  }
};

} // namespace gsched
