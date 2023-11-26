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
  asio::steady_timer timer_;
  std::string server_;
  std::string node_;
  NodeConfig::Entry cfg_;
  ConnConfig conn_cfg_;

  std::unique_ptr<Component> comp_;
  std::shared_ptr<proxy_type> proxy_;

  bool shutdown_{false};

public:
  SchedulerClient(asio::io_context &ctx, const std::string &server,
                  const std::string &node, NodeConfig::Entry cfg,
                  ConnConfig conn_cfg)
      : ctx_(ctx), timer_(ctx_), server_(server), node_(node),
        cfg_(std::move(cfg)), conn_cfg_(std::move(conn_cfg)),
        comp_(ComponentRegistry::Instance().LoadComponent(cfg_.library,
                                                          cfg_.component)) {
    CHECK(comp_) << "SchedulerClient LoadComponent failed";
    comp_->Init(this);
    Start();
  }

  bool HandleConnect(proxy_type *proxy) {
    proxy->OnAskRun([this, proxy]() { return HandleAskRun(proxy); });
    proxy->SendAskRun();
    return true;
  }
  bool HandleAskRun(proxy_type *proxy) {
    comp_->RunOnce();
    proxy->SendAskRun();
    return true;
  }

  void ComStart() { comp_->Start(); }
  void ComShutdown() { comp_->Shutdown(); }
  void ProxyStart() {
    proxy_ = proxy_type::Create(ctx_);
    proxy_->Socket().async_connect(
        server_, [this](const asio::error_code &error) {
          if (error) {
            LOG(ERROR) << "connect to SchedulerServer failed, waiting for "
                          "server to startup...";
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait([this](const asio::error_code &error) {
              if (!error) {
                ProxyStart();
              }
            });
          } else {
            proxy_->SetNode(node_);
            proxy_->SendNode();
            proxy_->SendConnect();

            proxy_->OnConnect([this, proxy = proxy_.get()]() {
              return HandleConnect(proxy);
            });
            proxy_->StartRecv();
          }
        });
  }
  void ProxyShutdown() {
    timer_.cancel();
    if (proxy_) {
      proxy_->Close();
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
  std::string GetNode() { return node_; }
  auto GetNodeConfig() { return cfg_; }
  auto GetConnConfig() { return conn_cfg_; }
};

} // namespace gsched
