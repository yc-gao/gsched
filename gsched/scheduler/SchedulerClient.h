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
            this->SendIdentity(identity_);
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
  using proxy_type = ServerProxy<Protocol>;

  std::string scheduler_;
  std::string identity_;
  NodeConfig::Entry cfg_;
  ConnConfig conn_cfg_;

  asio::io_context ctx_;
  std::unique_ptr<Component> comp_;

  std::shared_ptr<proxy_type> proxy_;

  bool shutdown_{false};

public:
  SchedulerClient(const std::string &scheduler, const std::string &identity,
                  NodeConfig::Entry cfg, ConnConfig conn_cfg)
      : scheduler_(scheduler), identity_(identity), cfg_(std::move(cfg)),
        conn_cfg_(std::move(conn_cfg)),
        comp_(ComponentRegistry::Instance().GetComponent(identity_, cfg_)) {
    CHECK(comp_) << "undefined component: " << identity_;
    comp_->AsyncComInit(&ctx_, conn_cfg_);
  }

  void HandleConnect(proxy_type *proxy) { proxy_->SendAskRun(); }
  void HandleAskRun(proxy_type *proxy) {
    comp_->RunOnce();
    if (!shutdown_) {
      proxy_->SendAskRun();
    }
  }

  void Start() {
    proxy_ = proxy_type::Create(ctx_, scheduler_, identity_);
    proxy_->OnConnect([this, proxy = proxy_.get()]() { HandleConnect(proxy); });
    proxy_->OnAskRun([this, proxy = proxy_.get()]() { HandleAskRun(proxy); });
    proxy_->Start();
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
