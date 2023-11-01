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
    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::ConnectRequest));
    Packet::make_connect(buf_.size(), buf_.data(), identity_);

    asio::async_write(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            OnFailure();
          } else {
            buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
            asio::async_read(
                socket_, asio::buffer(buf_),
                asio::transfer_exactly(buf_.size()),
                [this, self = this->shared_from_this()](
                    const asio::error_code &ec, std::size_t bytes_transferred) {
                  if (ec || bytes_transferred != buf_.size()) {
                    OnFailure();
                  } else {
                    Packet::Header *header =
                        reinterpret_cast<Packet::Header *>(buf_.data());
                    Packet::Response *body =
                        reinterpret_cast<Packet::Response *>(
                            buf_.data() + sizeof(Packet::Header));
                    if (body->error_code ||
                        body->req_type != Packet::PacketType::CONNECT) {
                      LOG(WARNING)
                          << "connect failed, error code: " << body->error_code;
                      OnFailure();
                    } else {
                      OnConnect(*body);
                    }
                  }
                });
          }
        });
  }

  void DoAskRun() {
    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::AskRunRequest));
    Packet::make_askrun(buf_.size(), buf_.data());
    asio::async_write(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            OnFailure();
          } else {
            DoReading();
          }
        });
  }

  void DoReading() {
    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
    asio::async_read(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            OnFailure();
          } else {
            Packet::Header *header =
                reinterpret_cast<Packet::Header *>(buf_.data());
            Packet::Response *body = reinterpret_cast<Packet::Response *>(
                buf_.data() + sizeof(Packet::Header));
            OnPacket(*body);
          }
        });
  }

  void OnPacket(const Packet::Response &resp) {
    switch (resp.req_type) {
    case Packet::PacketType::DISCONNECT:
      OnDisconnect(resp);
      break;
    case Packet::PacketType::ASKRUN:
      OnAskRun(resp);
      break;
    default:
      break;
    }
  }

  void OnFailure(std::function<void(Pointer)> func) {
    failure_callback_ = std::move(func);
  }
  void OnConnect(std::function<void(Pointer)> func) {
    conn_callback_ = std::move(func);
  }
  void OnAskRun(std::function<void(Pointer)> func) {
    askrun_callback_ = std::move(func);
  }
  void OnDisconnect(std::function<void(Pointer)> func) {
    disconn_callback_ = std::move(func);
  }

  void OnFailure() {
    if (failure_callback_) {
      failure_callback_(this->shared_from_this());
    }
  }

  void OnConnect(const Packet::Response &resp) {
    if (conn_callback_) {
      conn_callback_(this->shared_from_this());
    }
    DoAskRun();
  }
  void OnAskRun(const Packet::Response &resp) {
    if (askrun_callback_ && !resp.error_code) {
      askrun_callback_(this->shared_from_this());
    }
    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::RunDoneRequest));
    Packet::make_rundone(buf_.size(), buf_.data());
    asio::async_write(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            LOG(WARNING) << "send disconnect packet failed";
            OnFailure();
          } else {
            buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
            asio::async_read(
                socket_, asio::buffer(buf_),
                asio::transfer_exactly(buf_.size()),
                [this, self = this->shared_from_this()](
                    const asio::error_code &ec, std::size_t bytes_transferred) {
                  if (ec || bytes_transferred != buf_.size()) {
                    LOG(WARNING) << "send disconnect packet failed";
                    OnFailure();
                  } else {
                    DoAskRun();
                  }
                });
          }
        });
  }
  void OnDisconnect(const Packet::Response &resp) {
    if (disconn_callback_) {
      disconn_callback_(this->shared_from_this());
    }
  }

  void Disconnect() {
    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::DisconnectRequest));
    Packet::make_disconnect(buf_.size(), buf_.data());

    asio::async_write(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            LOG(WARNING) << "send disconnect packet failed";
          }
        });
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
  bool shutdown_{false};
  std::shared_ptr<ServerProxy<Protocol>> proxy_;

  std::string server_;
  std::string node_;
  Component *comp_;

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
    asio::post(ctx_, [this]() { proxy_->Disconnect(); });
  }
  void Run() {
    ctx_.run();
    LOG(INFO) << "node " << node_ << "shutdown success";
  }
};

} // namespace gsched
