#pragma once
#include <functional>
#include <memory>
#include <system_error>
#include <vector>

#include <asio.hpp>

#include "EventLoop.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class ServerProxy : public ProxyBase<Protocol, ServerProxy<Protocol>>,
                    public std::enable_shared_from_this<ServerProxy<Protocol>> {
  using self_type = ServerProxy<Protocol>;
  using proxy_type = ProxyBase<Protocol, self_type>;
  using pointer_type = std::shared_ptr<self_type>;

  asio::io_context &ctx_;
  typename Protocol::socket socket_;
  typename Protocol::endpoint endpoint_;
  std::string identity_;

  asio::error_code last_error_;

  ServerProxy(asio::io_context &ctx, typename Protocol::endpoint endpoint,
              std::string identity)
      : ctx_(ctx), socket_(ctx_), endpoint_(std::move(endpoint)),
        identity_(std::move(identity)), proxy_type(ctx_, socket_) {
    proxy_type::OnFailure(
        [this](const asio::error_code &error) { last_error_ = error; });
  }

public:
  void OnFailure(std::function<void(pointer_type)> func) {
    proxy_type::OnFailure([this, func = std::move(func)](
                              const asio::error_code &ec) { func(RefSelf()); });
  }
  void OnConnect(std::function<void(pointer_type)> func) {
    proxy_type::OnConnect(
        [this, func = std::move(func)](const void *, std::size_t) {
          func(RefSelf());
          return true;
        });
  }
  void OnDisconnect(std::function<void(pointer_type)> func) {
    proxy_type::OnDisconnect(
        [this, func = std::move(func)](const void *, std::size_t) {
          func(RefSelf());
        });
  }

  void OnAskRun(std::function<void(pointer_type)> func) {
    proxy_type::OnRequest(
        [this, func = std::move(func)](const void *buf, std::size_t size) {
          const Packet::ReqPacket *packet =
              reinterpret_cast<const Packet::ReqPacket *>(buf);
          switch (packet->type) {
          case Packet::ReqType::ASKRUN:
            func(RefSelf());
            return true;
            break;
          default:
            LOG(ERROR) << "OnRequest callback: undefined req type, type: "
                       << static_cast<int>(packet->type);
            proxy_type::OnFailure(asio::error::basic_errors::broken_pipe);
            return false;
            break;
          }
        });
  }
  void SendAskRun() { this->SendReq(Packet::ReqPacket::make_askrun()); }

  const asio::error_code &LastError() const { return last_error_; }

  void Start() {
    socket_.async_connect(
        endpoint_, [this, self = RefSelf()](const asio::error_code &error) {
          if (error) {
            proxy_type::OnFailure(error);
          } else {
            this->SendFire(Packet::FirePacket::make_identity(identity_));
            this->SendConnect();
            this->ReadLoop();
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
    proxy_->OnFailure([this](auto proxy) { HandleFailure(proxy); });
    proxy_->OnConnect([this](auto proxy) { HandleConnect(std::move(proxy)); });
    proxy_->OnAskRun([this](auto proxy) { HandleAskRun(std::move(proxy)); });
    proxy_->Start();
  }

  void HandleFailure(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    auto &&ec = proxy->LastError();
    LOG(ERROR) << "SchedulerClient::HandleFailure, msg: " << ec.message();
  }
  void HandleConnect(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    proxy->SendAskRun();
  }
  void HandleAskRun(std::shared_ptr<ServerProxy<Protocol>> proxy) {
    comp_->RunOnce();
    if (!shutdown_) {
      proxy->SendAskRun();
    }
  }

  void Shutdown() {
    comp_->Shutdown();
    shutdown_ = true;
    if (proxy_) {
      proxy_->Shutdown();
    }
  }
  void Run() {
    comp_->Start([this](const std::error_code &error) {
      if (error) {
        LOG(ERROR) << "init comp failed, msg: " << error.message();
      } else {
        Start();
      }
    });
    ctx_.run();
  }
};

} // namespace gsched
