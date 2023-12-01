#pragma once
#include <iostream>
#include <memory>
#include <string>
#include <system_error>

#include <asio.hpp>

#include "SchedulerProxy.h"
#include "gsched/common.h"
#include "gsched/comp/Component.h"
#include "gsched/config/config.h"

namespace gsched {

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = SchedulerProxy<Protocol>;

  asio::io_context &ctx_;

  std::string server_;
  std::string node_;

  NodeConfig::Entry cfg_;
  ConnConfig conn_cfg_;

  std::unique_ptr<Component> comp_;

  std::shared_ptr<proxy_type> proxy_;

public:
  SchedulerClient(asio::io_context &ctx, const std::string &server,
                  const std::string &node, NodeConfig::Entry cfg,
                  ConnConfig conn_cfg)
      : ctx_(ctx), server_(server), node_(node), cfg_(std::move(cfg)),
        conn_cfg_(std::move(conn_cfg)),
        comp_(ComponentRegistry::Instance().LoadComponent(cfg_.library,
                                                          cfg_.component)) {
    CHECK(comp_) << "load component failed";
    comp_->Init(this);
  }

  void HandleFailure(proxy_type *proxy, const std::error_code &ec) {}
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

  void ConnectServer(std::function<void(const std::error_code &)> cb) {
    auto proxy = proxy_type::Create(ctx_);
    proxy->Socket().async_connect(server_, [this, cb = std::move(cb), proxy](
                                               const asio::error_code &error) {
      if (!error) {
        proxy->SetNode(node_);
        proxy->SendNode();
        proxy->SendConnect();

        proxy->OnFailure(
            [this, proxy = proxy.get()](const std::error_code &ec) {
              HandleFailure(proxy, ec);
            });
        proxy->OnConnect(
            [this, proxy = proxy.get()]() { return HandleConnect(proxy); });
        proxy->StartRecvLoop();

        this->proxy_ = proxy;
      } else {
        cb(error);
      }
    });
  }

  void Start() {
    comp_->Start([this](const std::error_code &ec) {
      if (!ec) {
        ConnectServer([this](const std::error_code &ec) {
          if (ec) {
            GSCHED_LOG(ERROR)
                << "connect scheduler server failed, msg: " << ec.message();
            comp_->Shutdown();
          }
        });
      }
    });
  }

  void Shutdown() {
    proxy_->OnDisconnect([this]() { comp_->Shutdown(); });
    proxy_->Close();
  }

  asio::io_context &GetCtx() { return ctx_; }
  std::string GetNode() { return node_; }
  auto GetNodeConfig() { return cfg_; }
  auto GetConnConfig() { return conn_cfg_; }
};

} // namespace gsched
