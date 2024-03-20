#pragma once
#include <cstdint>
#include <system_error>
#include <unistd.h>

#include <memory>
#include <string>
#include <unordered_map>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "AppConfig.h"
#include "ComponentImpl.h"
#include "ComponentRegistry.h"
#include "SchedulerEndpoint.h"
#include "SchedulerPolicy.h"
#include "common.h"
#include "gsched/Component.h"
#include "logging.h"

namespace gsched {

class SchedulerServer {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  SchedulerPolicy policy_;

  asio::local::stream_protocol::acceptor acceptor_;

  std::unordered_map<std::string, std::shared_ptr<SchedulerEndpoint>>
      node2client_;
  std::error_code ec_;

  void DoAccept() {
    acceptor_.async_accept([this](const asio::error_code &ec, auto peer) {
      if (ec == asio::error::operation_aborted) {
        return;
      }
      if (ec) {
        ec_ = ec;
        return;
      }

      auto client = SchedulerEndpoint::Create(std::move(peer));
      client->OnFault([this](const asio::error_code &ec) {
        GSCHED_ERROR << "[gsched-server] recv msg failed: " << ec.message();
      });
      client->OnConnect([this, client = client.get()](std::string node) {
        node2client_.emplace(node, client->shared_from_this());
        client->OnFault([this, node](const asio::error_code &ec) {
          GSCHED_ERROR << "[gsched-server] recv msg failed, node: " << node
                       << ", msg: " << ec.message();
          node2client_.erase(node);
        });
        if (node2client_.size() == cfg_.nodes.size()) {
          for (auto &&item : node2client_) {
            item.second->Reply(
                -1, [this, node = item.first](const asio::error_code &ec) {
                  if (ec) {
                    GSCHED_ERROR << "[gsched-server] reply connect failed: "
                                 << ec.message();
                    node2client_.erase(node);
                  }
                });
            item.second->OnAskRun([this, node = item.first]() {
              policy_.DoAskRun(node);
              return true;
            });
          }
        }
        return true;
      });
      client->StartRecv();

      DoAccept();
    });
  }

public:
  SchedulerServer(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), policy_(ctx_, cfg_),
        acceptor_(*ctx_, (unlink(GSCHED_SERVER_PATH), GSCHED_SERVER_PATH)) {
    policy_.OnRun([this](const std::string &node, std::int64_t frame) {
      auto client = node2client_.at(node);
      client->OnAskRun([this, node]() {
        policy_.DoAskRun(node);
        return true;
      });
      client->Reply(frame, [this, node](const asio::error_code &ec) {
        if (ec) {
          GSCHED_ERROR << "[gsched-server] reply askrun failed: "
                       << ec.message();
          node2client_.erase(node);
        }
      });
    });
    policy_.OnStop([this](const std::string &node) {
      auto client = node2client_.at(node);
      client->OnClose([this, node]() {
        node2client_.erase(node);
        return false;
      });
      client->Close([this, node](const asio::error_code &ec) {
        if (ec) {
          GSCHED_ERROR << "[gsched-server] close failed: " << ec.message();
          node2client_.erase(node);
        }
      });
    });
    DoAccept();
  }
  std::error_code GetLastError() const { return ec_; }
  void Stop() {
    acceptor_.cancel();
    policy_.Stop();
  }
};

class SchedulerClient {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;
  const gsched::NodeConfig node_;

  asio::steady_timer timer_;

  std::unique_ptr<Component> comp_;
  std::error_code ec_;

  template <typename F>
  void DoConnect(asio::local::stream_protocol::endpoint endpoint, F &&cb,
                 int retry = 10) {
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

  void DoAskRunLoop(std::shared_ptr<SchedulerEndpoint> server) {
    server->OnReply([this, server = server.get()](std::int64_t frame) mutable {
      auto impl = comp_->GetImpl();
      impl->SetFrame(frame);
      impl->PreProc();
      comp_->Proc();
      impl->PostProc();
      DoAskRunLoop(server->shared_from_this());
      return true;
    });
    server->AskRun([this](const asio::error_code &ec) {
      if (ec) {
        ec_ = ec;
        GSCHED_ERROR << "[gsched-loader] askrun failed: " << ec.message();
      }
    });
  }

public:
  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  gsched::NodeConfig node)
      : ctx_(ctx), cfg_(std::move(cfg)), node_(std::move(node)), timer_(*ctx_),
        comp_(ComponentRegistry::Instance()->CreateComponent(node_.library,
                                                             node_.component)) {
    DoConnect(
        GSCHED_SERVER_PATH, [this](const asio::error_code &ec,
                                   std::shared_ptr<SchedulerEndpoint> server) {
          if (ec) {
            ec_ = ec;
            return;
          } else {
            server->OnFault([this](const asio::error_code &ec) {
              ec_ = ec;
              GSCHED_ERROR << "[gsched-loader] recv msg from server failed: "
                           << ec.message();
            });
            server->OnClose([server = server.get()]() {
              server->Close([](auto &&) {});
              return false;
            });
            server->StartRecv();

            server->OnReply([this, server = server.get()](auto) {
              comp_->GetImpl()->Init(cfg_, node_);
              DoAskRunLoop(server->shared_from_this());
              return true;
            });
            server->Connect(node_.node, [this](const asio::error_code &ec) {
              if (ec) {
                ec_ = ec;
                GSCHED_ERROR << "[gsched-loader] connect failed: "
                             << ec.message();
              }
            });
          }
        });
  }
  std::error_code GetLastError() const { return ec_; }
};

} // namespace gsched
