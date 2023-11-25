#pragma once
#include <memory>
#include <string>

#include <asio.hpp>

#include "SchedulerProxy.h"
#include "common.h"
#include "comp/Component.h"
#include "config/config.h"

namespace gsched {

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = SchedulerProxy<Protocol>;

  asio::io_context &ctx_;
  std::string server_;
  std::string identity_;
  NodeConfig::Entry cfg_;
  ConnConfig conn_cfg_;

  std::unique_ptr<Component> comp_;
  std::shared_ptr<proxy_type> proxy_;

  bool shutdown_{false};

public:
  SchedulerClient(asio::io_context &ctx, const std::string &server,
                  const std::string &identity, NodeConfig::Entry cfg,
                  ConnConfig conn_cfg)
      : ctx_(ctx), server_(server), identity_(identity), cfg_(std::move(cfg)),
        conn_cfg_(std::move(conn_cfg)),
        comp_(ComponentRegistry::Instance().LoadComponent(cfg_.library,
                                                          cfg_.component)) {
    CHECK(comp_) << "SchedulerClient LoadComponent failed";
    comp_->Init(this);
    Start();
  }

  bool HandleConnect(proxy_type *proxy) {
    proxy->OnAskRun([this, proxy]() { return HandleAskRun(proxy); });
    proxy->OnDisconnect([this, proxy]() { HandleDisconnect(proxy); });
    proxy->SendAskRun();
    return true;
  }
  bool HandleAskRun(proxy_type *proxy) {
    comp_->RunOnce();
    if (!shutdown_) {
      proxy->SendAskRun();
    }
    return true;
  }
  void HandleDisconnect(proxy_type *proxy) {}

  void ComStart() { comp_->Start(); }
  void ComShutdown() { comp_->Shutdown(); }
  void ProxyStart() {
    proxy_ = proxy_type::Create(ctx_);
    proxy_->Socket().async_connect(
        server_, [this](const asio::error_code &error) {
          if (error) {
            LOG(ERROR) << "SchedulerClient connect to server failed, msg: "
                       << error.message();
          } else {
            proxy_->OnConnect([this, proxy = proxy_.get()]() {
              return HandleConnect(proxy);
            });
            proxy_->SetIdentity(identity_);
            proxy_->SendIdentity();
            proxy_->SendConnect();
            proxy_->StartRecv();
          }
        });
  }
  void ProxyShutdown() {
    if (proxy_) {
      proxy_->SendDisconnect();
    }
  }

  void Start() {
    ComStart();
    ProxyStart();
  }

  void Shutdown() {
    shutdown_ = true;
    ProxyShutdown();
    ComShutdown();
  }

  asio::io_context &GetCtx() { return ctx_; }
  std::string GetIdentity() { return identity_; }
  auto GetNodeConfig() { return cfg_; }
  auto GetConnConfig() { return conn_cfg_; }
};

} // namespace gsched
