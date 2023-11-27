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

  void ProxyStart(int retry, std::function<void(std::error_code)> cb) {
    proxy_ = proxy_type::Create(ctx_);
    proxy_->Socket().async_connect(server_, [this, retry, cb](
                                                const asio::error_code &error) {
      if (error) {
        if (retry) {
          timer_.expires_after(std::chrono::milliseconds(100));
          timer_.async_wait([this, retry, cb](const asio::error_code &error) {
            if (!error) {
              ProxyStart(retry - 1, cb);
            } else {
              cb(error);
            }
          });
        } else {
          cb(error);
        }
      } else {
        proxy_->SetNode(node_);
        proxy_->SendNode();
        proxy_->SendConnect();

        proxy_->OnConnect(
            [this, proxy = proxy_.get()]() { return HandleConnect(proxy); });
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
    comp_->Start([this](std::error_code ec) {
      if (ec) {
        LOG(ERROR) << "start component failed, msg: " << ec.message();
        return;
      }
      ProxyStart(10, [this](std::error_code ec) {
        LOG(ERROR) << "connect scheduler server failed, msg: " << ec.message();
        proxy_.reset();
        Shutdown();
      });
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
