#pragma once
#include <iostream>
#include <memory>
#include <vector>

#include "asio/connect.hpp"
#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"
#include "asio/steady_timer.hpp"

#include "Proxy.h"
#include "gsched/AppConfig.h"
#include "gsched/com/IOComponent.h"
#include "gsched/common.h"
#include "gsched/component/Component.h"
#include "gsched/component/ComponentRegistry.h"

namespace gsched {

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;
  using server_proxy = scheduler_detail::BaseProxy<Protocol>;

  asio::io_context &ctx_;
  asio::steady_timer timer_;

  const NodeConfig node_;
  const std::vector<ConnConfig> conns_;

  std::unique_ptr<Component> comp_;

  bool running_{true};

public:
  SchedulerClient(asio::io_context &ctx, NodeConfig node,
                  std::vector<ConnConfig> conns)
      : ctx_(ctx), timer_(ctx_), node_(std::move(node)),
        conns_(std::move(conns)),
        comp_(ComponentRegistry::Instance()->CreateComponent(node_.library,
                                                             node_.component)) {
    GSCHED_CHECK(comp_);
    DoConnect();
  }

  void DoConnect(int retry = 10) {
    GSCHED_CHECK(retry);

    auto proxy = server_proxy::Create(Protocol::socket(ctx_));
    proxy->Socket().async_connect(
        GSCHED_SERVER_PATH, [this, retry, proxy](const asio::error_code &ec) {
          if (!ec) {
            GSCHED_DLOG(INFO)
                << node_.name << " connect to master" << std::endl;
            proxy->OnConnect([this, proxy = proxy.get()](std::string peer) {
              HandleConnect(std::move(peer), proxy);
            });
            proxy->StartRecv();

            proxy->SendConnect(node_.name);
          } else {
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait([this, retry](const asio::error_code &ec) {
              GSCHED_CHECK(!ec);
              DoConnect(retry - 1);
            });
          }
        });
  }

  void HandleConnect(std::string peer, server_proxy *proxy) {
    proxy->OnAskrun([this, proxy]() {
      GSCHED_DLOG(INFO) << node_.name << " recv askrun from master"
                        << std::endl;
      HandleAskrun(proxy);
    });
    proxy->OnDisconnect([this, proxy]() {
      GSCHED_DLOG(INFO) << node_.name << " recv disconnect from master"
                        << std::endl;
      HandleDisconnect(proxy);
    });

    if (auto tmp = dynamic_cast<IOComponent *>(comp_.get())) {
      tmp->Init(this, [this, proxy = proxy->shared_from_this()]() {
        GSCHED_DLOG(INFO) << node_.name << " send askrun to master"
                          << std::endl;
        proxy->SendAskrun();
      });
    } else {
      GSCHED_DLOG(INFO) << node_.name << " send askrun to master" << std::endl;
      proxy->SendAskrun();
    }
  }
  void HandleAskrun(server_proxy *proxy) {
    GSCHED_DLOG(INFO) << "component " << node_.name << " start" << std::endl;
    comp_->RunOnce();
    GSCHED_DLOG(INFO) << "component " << node_.name << " end" << std::endl;
    if (auto tmp = dynamic_cast<IOComponent *>(comp_.get())) {
      tmp->Sync([this, proxy = proxy->shared_from_this()]() {
        GSCHED_DLOG(INFO) << node_.name << " send askrun to master"
                          << std::endl;
        proxy->SendAskrun();
      });
    } else {
      GSCHED_DLOG(INFO) << node_.name << " send askrun to master" << std::endl;
      proxy->SendAskrun();
    }
  }
  void HandleDisconnect(server_proxy *proxy) {
    if (auto tmp = dynamic_cast<IOComponent *>(comp_.get())) {
      tmp->Stop();
    }
  }

  auto &GetCtx() { return ctx_; }
  auto GetConns() { return conns_; }
  auto GetNodeConfig() { return node_; }

  void Stop() { running_ = false; }
};
} // namespace gsched
