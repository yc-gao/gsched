#pragma once
#include <unistd.h>

#include <cstdint>
#include <memory>
#include <system_error>

#include "AppConfig.h"
#include "ComponentImpl.h"
#include "ComponentRegistry.h"
#include "SchedulerEndpoint.h"
#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"
#include "common.h"
#include "gsched/Component.h"
#include "logging.h"

namespace gsched {

class SchedulerClient {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;
  const gsched::NodeConfig node_;

  asio::steady_timer timer_;

  std::unique_ptr<Component> comp_;
  std::error_code ec_;

  template <typename F>
  void DoConnect(asio::local::stream_protocol::endpoint endpoint, F &&cb,
                 int retry = 100) {
    auto server = SchedulerEndpoint::Create(ctx_);
    server->Socket().async_connect(
        endpoint, [this, server, endpoint, cb = std::forward<F>(cb),
                   retry](const asio::error_code &ec) mutable {
          if (!ec) {
            std::forward<F>(cb)(ec, server);
          } else {
            if (retry > 0) {
              timer_.expires_after(std::chrono::milliseconds(100));
              timer_.async_wait([this, endpoint, cb = std::forward<F>(cb),
                                 retry](const asio::error_code &ec) mutable {
                if (!ec) {
                  DoConnect(endpoint, std::forward<F>(cb), retry - 1);
                } else {
                  std::forward<F>(cb)(ec, nullptr);
                }
              });
            } else {
              std::forward<F>(cb)(ec, nullptr);
            }
          }
        });
  }

  void DoAskRunLoop(SchedulerEndpoint *server) {
    server->OnReply([this, server](std::int64_t frame) mutable {
      auto impl = comp_->GetImpl();
      impl->SetFrame(frame);
      impl->PreProc();
      comp_->Proc();
      impl->PostProc();
      DoAskRunLoop(server);
      return true;
    });
    server->AskRun([this](const asio::error_code &ec) {
      if (ec) {
        ec_ = ec;
        GSCHED_ERROR << "[gsched-loader] askrun failed, msg: " << ec.message();
      }
    });
  }

 public:
  GSCHED_NOCOPY(SchedulerClient)
  GSCHED_NOMOVE(SchedulerClient)

  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  gsched::NodeConfig node)
      : ctx_(ctx),
        cfg_(std::move(cfg)),
        node_(std::move(node)),
        timer_(*ctx_),
        comp_(ComponentRegistry::Instance()->CreateComponent(node_.library,
                                                             node_.component)) {
    GSCHED_INFO << "comp ptr: " << comp_.get() << ", node: " << node_.node;
    DoConnect(
        GSCHED_SERVER_PATH, [this](const asio::error_code &ec,
                                   std::shared_ptr<SchedulerEndpoint> server) {
          if (ec) {
            ec_ = ec;
            return;
          } else {
            server->OnFault(
                [this](const asio::error_code &ec) {
                  ec_ = ec;
                  GSCHED_ERROR
                      << "[gsched-loader] recv msg from server failed, msg: "
                      << ec.message();
                });
            server->OnClose([server = server.get()]() {
              server->Close([](auto &&) {});
              return false;
            });
            server->StartRecv();

            server->OnReply([this, server = server.get()](auto) {
              GSCHED_INFO << "comp ptr: " << comp_.get()
                          << ", node: " << node_.node;
              comp_->GetImpl()->Init(cfg_, node_);
              DoAskRunLoop(server);
              return true;
            });
            server->Connect(node_.node, [this](const asio::error_code &ec) {
              if (ec) {
                ec_ = ec;
                GSCHED_ERROR << "[gsched-loader] connect failed, msg: "
                             << ec.message();
              }
            });
          }
        });
  }
  std::error_code GetLastError() const { return ec_; }
};

}  // namespace gsched
