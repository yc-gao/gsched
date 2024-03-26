#pragma once
#include <unistd.h>

#include <cstdint>
#include <memory>
#include <string>
#include <system_error>
#include <unordered_map>

#include "AppConfig.h"
#include "ComponentImpl.h"
#include "ComponentRegistry.h"
#include "SchedulerEndpoint.h"
#include "SchedulerPolicy.h"
#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"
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
        ec_ = ec;
        GSCHED_ERROR << "[gsched-server] recv msg failed, msg: "
                     << ec.message();
      });
      client->OnConnect([this, client = client.get()](std::string node) {
        client->OnFault([this, node](const asio::error_code &ec) {
          ec_ = ec;
          GSCHED_ERROR << "[gsched-server] recv msg failed, node: " << node
                       << ", msg: " << ec.message();
          node2client_.erase(node);
        });
        node2client_.emplace(node, client->shared_from_this());
        if (node2client_.size() == cfg_.nodes.size()) {
          for (auto &&item : node2client_) {
            item.second->OnAskRun([this, node = item.first]() {
              policy_.DoAskRun(node);
              return true;
            });
            item.second->Reply(
                -1, [this, node = item.first](const asio::error_code &ec) {
                  if (ec) {
                    ec_ = ec;
                    GSCHED_ERROR
                        << "[gsched-server] reply connect failed, node: "
                        << node << ", msg: " << ec.message();
                    node2client_.erase(node);
                  }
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
      : ctx_(ctx),
        cfg_(std::move(cfg)),
        policy_(ctx_, cfg_),
        acceptor_(*ctx_, (unlink(GSCHED_SERVER_PATH), GSCHED_SERVER_PATH)) {
    policy_.OnRun([this](const std::string &node, std::int64_t frame) {
      auto client = node2client_.at(node);
      client->OnAskRun([this, node]() {
        policy_.DoAskRun(node);
        return true;
      });
      client->Reply(frame, [this, node](const asio::error_code &ec) {
        if (ec) {
          ec_ = ec;
          GSCHED_ERROR << "[gsched-server] reply askrun failed, node: " << node
                       << ", msg: " << ec.message();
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
          ec_ = ec;
          GSCHED_ERROR << "[gsched-server] close failed, node: " << node
                       << ", msg: " << ec.message();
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

}  // namespace gsched
