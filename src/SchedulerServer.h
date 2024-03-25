#pragma once
#include <cstdint>
#include <functional>
#include <system_error>
#include <unistd.h>

#include <memory>
#include <string>
#include <unordered_map>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"

#include "AppConfig.h"
#include "SchedulerEndpoint.h"
#include "SchedulerPolicy.h"
#include "common.h"
#include "logging.h"

namespace gsched {

class SchedulerServer : public std::enable_shared_from_this<SchedulerServer> {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  SchedulerPolicy policy_;

  asio::local::stream_protocol::acceptor acceptor_;

  std::unordered_map<std::string, std::shared_ptr<SchedulerEndpoint>>
      node2client_;

  std::error_code last_ec_;
  std::function<void(const asio::error_code &)> stop_cb_;

  void DoAccept() {
    acceptor_.async_accept([this](const asio::error_code &ec, auto peer) {
      if (ec == asio::error::operation_aborted) {
        return;
      }
      if (ec) {
        last_ec_ = ec;
        return;
      }

      auto client = SchedulerEndpoint::Create(std::move(peer));
      client->OnFault([this](const asio::error_code &ec) {
        GSCHED_ERROR << "[gsched-server] recv msg failed"
                     << ", msg: " << ec.message();
        last_ec_ = ec;
      });
      client->OnConnect([this, client = client.get()](std::string node) {
        node2client_.emplace(node, client->shared_from_this());
        client->OnFault([this, node](const asio::error_code &ec) {
          GSCHED_ERROR << "[gsched-server] recv msg failed, node: " << node
                       << ", msg: " << ec.message();
          last_ec_ = ec;
          node2client_.erase(node);
        });
        if (node2client_.size() == cfg_.nodes.size()) {
          for (auto &&item : node2client_) {
            item.second->Reply(
                -1, [this, node = item.first](const asio::error_code &ec) {
                  if (ec) {
                    GSCHED_ERROR << "[gsched-server] reply connect failed: "
                                 << ec.message();
                    last_ec_ = ec;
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

  void DoStop(const asio::error_code &ec) {
    if (stop_cb_) {
      stop_cb_(ec);
    }
  }

public:
  virtual ~SchedulerServer() {
    if (stop_cb_) {
      stop_cb_(last_ec_);
    }
  }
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
          GSCHED_ERROR << "[gsched-server] reply askrun failed"
                       << ", msg: " << ec.message();
          last_ec_ = ec;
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
          last_ec_ = ec;
          node2client_.erase(node);
        }
      });
    });
    DoAccept();
  }
  void Stop() {
    acceptor_.cancel();
    policy_.Stop();
  }
  void OnStop(std::function<void(const asio::error_code &)> cb) {
    stop_cb_ = std::move(cb);
  }
};

} // namespace gsched
