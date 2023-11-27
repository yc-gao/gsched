#pragma once
#include <memory>
#include <string>

#include <asio.hpp>
#include <system_error>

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

  void ConnectServer(std::function<void(std::error_code)> cb, int retry = 10) {
    auto proxy = proxy_type::Create(ctx_);
    proxy->Socket().async_connect(server_, [this, cb, retry, proxy](
                                               const asio::error_code &error) {
      if (error) {
        if (retry) {
          timer_.expires_after(std::chrono::milliseconds(100));
          timer_.async_wait([this, cb, retry](const asio::error_code &error) {
            if (!error) {
              ConnectServer(cb, retry - 1);
            } else {
              cb(error);
            }
          });
        } else {
          cb(error);
        }
      } else {
        proxy->SetNode(node_);
        proxy->SendNode();
        proxy->SendConnect();

        proxy->OnConnect(
            [this, proxy = proxy.get()]() { return HandleConnect(proxy); });
        proxy->StartRecv();

        this->proxy_ = proxy;
      }
    });
  }

  void Start() {
    comp_->Start([this](std::error_code ec) {
      if (ec) {
        LOG(ERROR) << "start component failed, msg: " << ec.message();
      } else {
        ConnectServer([this](std::error_code ec) {
          if (ec) {
            LOG(ERROR) << "connect scheduler server failed, msg: "
                       << ec.message();
            Shutdown();
          }
        });
      }
    });
  }

  void Shutdown() {
    timer_.cancel();
    if (proxy_) {
      proxy_->OnDisconnect([this]() { comp_->Shutdown(); });
      proxy_->Close();
    } else {
      comp_->Shutdown();
    }
  }

  asio::io_context &GetCtx() { return ctx_; }
  std::string GetNode() { return node_; }
  auto GetNodeConfig() { return cfg_; }
  auto GetConnConfig() { return conn_cfg_; }
};

} // namespace gsched
