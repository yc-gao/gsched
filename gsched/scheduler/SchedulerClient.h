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

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;

  class ServerProxy : public std::enable_shared_from_this<ServerProxy> {
    using Pointer = std::shared_ptr<ServerProxy>;

    asio::io_context &ctx_;
    Protocol::socket socket_;
    Protocol::endpoint endpoint_;

    std::function<void(Pointer)> failure_callback_;
    std::function<bool(Pointer)> conn_callback_;
    std::function<bool(Pointer)> resp_callback_;

    std::string identity_;
    std::vector<char> buf_;

  public:
    ServerProxy(asio::io_context &ctx, const Protocol::endpoint &endpoint,
                const std::string &identity)
        : ctx_(ctx), socket_(ctx_), endpoint_(endpoint), identity_(identity) {}

    void Start() {
      socket_.async_connect(endpoint_, [this, self = this->shared_from_this()](
                                           const asio::error_code &error) {
        if (error) {
          LOG(WARNING) << "connect failed: " << error.message();
          OnFailure();
          return;
        }
        DoConnect();
      });
    }

    void DoConnect() {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::ConnectRequest));
      Packet::make_connect(buf_.size(), buf_.data(), identity_);

      asio::async_write(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              OnFailure();
              return;
            }
            buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
            asio::async_read(
                socket_, asio::buffer(buf_), asio::transfer_all(),
                [this, self = this->shared_from_this()](
                    const asio::error_code &ec, std::size_t bytes_transferred) {
                  if (ec || bytes_transferred != buf_.size()) {
                    OnFailure();
                    return;
                  }
                  Packet::Header *header =
                      reinterpret_cast<Packet::Header *>(buf_.data());
                  Packet::Response *body = reinterpret_cast<Packet::Response *>(
                      buf_.data() + sizeof(Packet::Header));
                  if (body->error_code ||
                      body->req_type != Packet::PacketType::CONNECT) {
                    LOG(WARNING)
                        << "connect failed, error code: " << body->error_code;
                    OnFailure();
                    return;
                  }
                  OnConnect();
                });
          });
    }

    void DoRunning() {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      asio::async_read(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              OnFailure();
              return;
            }
            Packet::Header *header =
                reinterpret_cast<Packet::Header *>(buf_.data());
            Packet::Response *body = reinterpret_cast<Packet::Response *>(
                buf_.data() + sizeof(Packet::Header));
            OnResponse(*body);
          });
    }

    void OnFailure(std::function<void(Pointer)> func) {
      failure_callback_ = std::move(func);
    }
    void OnConnect(std::function<bool(Pointer)> func) {
      conn_callback_ = std::move(func);
    }
    void OnResponse(std::function<bool(Pointer)> func) {
      resp_callback_ = std::move(func);
    }

    void OnFailure() {
      if (failure_callback_) {
        failure_callback_(this->shared_from_this());
      }
    }
    void OnConnect() {
      if (conn_callback_ && conn_callback_(this->shared_from_this())) {
        DoRunning();
      }
    }
    void OnResponse(const Packet::Response &resp) {
      if (resp_callback_ && resp_callback_(this->shared_from_this())) {
        DoRunning();
      }
    }

    static Pointer Create(asio::io_context &ctx,
                          const Protocol::endpoint &endpoint,
                          const std::string &identity) {
      return Pointer(new ServerProxy(ctx, endpoint, identity));
    }
  };

  asio::io_context ctx_;
  bool shutdown_{false};

  std::string server_;
  std::string node_;
  Component *comp_;

public:
  SchedulerClient(const std::string &server, const std::string &node)
      : server_(server), node_(node),
        comp_(ComponentFactory::Instance().GetComponent(node_)) {
    CHECK(!comp_) << "undefined component: " << node_;
    Start();
  }

  void Start() {
    auto proxy = ServerProxy::Create(ctx_, server_, node_);
    proxy->OnFailure([this](auto proxy) { HandleFailure(std::move(proxy)); });
    proxy->OnConnect(
        [this](auto proxy) { return HandleConnect(std::move(proxy)); });
    proxy->Start();
  }

  void HandleFailure(std::shared_ptr<ServerProxy> proxy) {
    if (!shutdown_) {
      Start();
    }
  }
  bool HandleConnect(std::shared_ptr<ServerProxy> proxy) {
    if (shutdown_) {
      return false;
    }
    proxy->OnResponse(
        [this](auto proxy) { return HandleResp(std::move(proxy)); });
    return true;
  }
  bool HandleResp(std::shared_ptr<ServerProxy> proxy) {
    if (shutdown_) {
      return false;
    }
    return true;
  }

  void Shutdown() { shutdown_ = true; }
  void Run() { ctx_.run(); }
};

} // namespace gsched
