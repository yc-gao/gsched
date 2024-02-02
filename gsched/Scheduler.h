#pragma once
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"
#include "asio/read.hpp"
#include "asio/streambuf.hpp"
#include "asio/write.hpp"

#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/Defer.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

namespace scheduler_detail {

struct Packet {
  enum Type {
    CONNECT,
    BARRIER,
    ASKRUN,
    CLOSE,
    REPLY,
  };

  Type type;
  union {
    char node[64]; // for CONNECT type
    int code;      // for REPLY type
  };
};

class SchedulerEndpoint
    : public std::enable_shared_from_this<SchedulerEndpoint> {
  asio::local::stream_protocol::socket sock_;

  // send fields
  // TODO: maybe use packet pool
  std::deque<std::unique_ptr<Packet>> sbuf_;

  // recv fields
  asio::streambuf rbuf_;
  std::function<void(std::string)> connect_cb_;
  std::function<void()> barrier_cb_;
  std::function<void()> askrun_cb_;
  std::function<void()> close_cb_;
  std::function<void(int)> reply_cb_;

  // common
  bool running_{true};

  SchedulerEndpoint(asio::local::stream_protocol::socket sock)
      : sock_(std::move(sock)) {}

public:
  // send
  void StartSend() {
    const Packet *packet = sbuf_.front().get();
    asio::async_write(sock_, asio::buffer(packet, sizeof(Packet)),
                      [this, self = this->shared_from_this()](
                          const asio::error_code &ec, std::size_t) {
                        GSCHED_CHECK(!ec) << ec.message();
                        sbuf_.pop_front();
                        if (sbuf_.size()) {
                          StartSend();
                        }
                      });
  }
  void SendPacket(std::unique_ptr<Packet> packet) {
    GSCHED_CHECK(running_) << "send on closed socket";
    sbuf_.emplace_back(std::move(packet));
    if (sbuf_.size() == 1) {
      StartSend();
    }
  }
  void Connect(const std::string &node) {
    GSCHED_CHECK(node.size() <= (sizeof(Packet::node) - 1));
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::CONNECT;
    strncpy(packet->node, node.c_str(), sizeof(Packet::node));
    SendPacket(std::move(packet));
  }
  void Barrier() {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::BARRIER;
    SendPacket(std::move(packet));
  }
  void AskRun() {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::ASKRUN;
    SendPacket(std::move(packet));
  }
  void Close() {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::CLOSE;
    SendPacket(std::move(packet));
    running_ = false;
  }
  void Reply(int code = 0) {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::REPLY;
    packet->code = code;
    SendPacket(std::move(packet));
  }

  // recv
  void StartRecv() {
    asio::async_read(
        sock_, rbuf_, asio::transfer_at_least(sizeof(Packet) - rbuf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t) {
          GSCHED_CHECK(!ec) << ec.message();
          while (rbuf_.size() >= sizeof(Packet)) {
            GSCHED_DEFER(rbuf_.consume(sizeof(Packet)));
            const Packet *packet =
                reinterpret_cast<const Packet *>(rbuf_.data().data());
            switch (packet->type) {
            case Packet::CONNECT: {
              auto func = std::move(connect_cb_);
              func(packet->node);
            } break;
            case Packet::BARRIER: {
              auto func = std::move(barrier_cb_);
              func();
            } break;
            case Packet::ASKRUN: {
              auto func = std::move(askrun_cb_);
              func();
            } break;
            case Packet::CLOSE: {
              // exit
              auto func = std::move(close_cb_);
              func();
              return;
            } break;
            case Packet::REPLY: {
              auto func = std::move(reply_cb_);
              func(packet->code);
            } break;
            default:
              GSCHED_FATAL << "unknown packet type: " << packet->type;
              break;
            }
          }
          StartRecv();
        });
  }
  template <typename F> void OnConnect(F &&cb) {
    connect_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnBarrier(F &&cb) {
    barrier_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnAskRun(F &&cb) {
    askrun_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnClose(F &&cb) {
    close_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnReply(F &&cb) {
    reply_cb_ = std::forward<F>(cb);
  }

  asio::local::stream_protocol::socket &Socket() { return sock_; }
  static std::shared_ptr<SchedulerEndpoint>
  Create(asio::local::stream_protocol::socket sock) {
    return std::shared_ptr<SchedulerEndpoint>(
        new SchedulerEndpoint(std::move(sock)));
  }
  static std::shared_ptr<SchedulerEndpoint> Create(asio::io_context *ctx) {
    return Create(asio::local::stream_protocol::socket(*ctx));
  }
  static std::shared_ptr<SchedulerEndpoint> Create(asio::io_context &ctx) {
    return Create(&ctx);
  }
};

class SchedulerPolicy {
  struct NodeContext {
    std::string node;
    std::uint64_t wcet;
    std::uint64_t frame; // how many frames have done
    bool free;
  };

  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  asio::steady_timer timer_;

  std::function<void(const std::string &)> run_cb_;
  std::function<void(const std::string &)> stop_cb_;

  std::vector<NodeContext> nodes_;

  bool running_{true};

  NodeContext &Node2Context(const std::string &node) {
    return *std::find_if(nodes_.begin(), nodes_.end(),
                         [&](const auto &c) { return c.node == node; });
  }

  void DoFree(const std::string &node) {
    auto iter = std::find_if(nodes_.begin(), nodes_.end(),
                             [&](const auto &n) { return n.node == node; });
    GSCHED_CHECK(iter != nodes_.end() && !iter->free);
    iter->free = true;
    iter->frame++;
  }

  void DoStartup(std::uint64_t timestamp = 0, std::size_t idx = 0,
                 std::uint64_t end_timestamp = 0) {
    if (idx >= cfg_.pipeline.startup.size()) {
      if (timestamp < end_timestamp) {
        timer_.expires_after(
            std::chrono::nanoseconds(end_timestamp - timestamp));
        timer_.async_wait(
            [this, idx, end_timestamp](const asio::error_code &ec) {
              GSCHED_CHECK(!ec) << ec.message();
              DoStartup(end_timestamp, idx, end_timestamp);
            });
      } else {
        if (running_) {
          DoLoop();
        } else {
          DoShutdown();
        }
      }
    } else {
      auto &task = cfg_.pipeline.startup[idx];
      if (timestamp < task.timestamp) {
        timer_.expires_after(
            std::chrono::nanoseconds(task.timestamp - timestamp));
        timer_.async_wait([this, task_tm = task.timestamp, idx,
                           end_timestamp](const asio::error_code &ec) {
          GSCHED_CHECK(!ec) << ec.message();
          DoStartup(task_tm, idx, end_timestamp);
        });
      } else {
        auto &node_ctx = Node2Context(task.node);
        if (node_ctx.free &&
            std::all_of(task.syncs.begin(), task.syncs.end(),
                        [&](const auto &sync) {
                          return Node2Context(sync.node).frame >=
                                 (node_ctx.frame + sync.frame);
                        })) {
          run_cb_(node_ctx.node);
          node_ctx.free = false;
          DoStartup(timestamp, idx + 1,
                    std::max(end_timestamp, node_ctx.wcet + timestamp));
        } else {
          GSCHED_ERROR << node_ctx.node << " can not dispatch"
                       << ", free: " << node_ctx.free;
          timer_.expires_after(std::chrono::microseconds(100));
          timer_.async_wait([this, timestamp, idx,
                             end_timestamp](const asio::error_code &ec) {
            GSCHED_CHECK(!ec) << ec.message();
            DoStartup(timestamp, idx, end_timestamp);
          });
        }
      }
    }
  }
  void DoLoop(std::uint64_t timestamp = 0, std::size_t idx = 0,
              std::uint64_t end_timestamp = 0) {
    if (idx >= cfg_.pipeline.loop.size()) {
      if (timestamp < end_timestamp) {
        timer_.expires_after(
            std::chrono::nanoseconds(end_timestamp - timestamp));
        timer_.async_wait(
            [this, idx, end_timestamp](const asio::error_code &ec) {
              GSCHED_CHECK(!ec) << ec.message();
              DoLoop(end_timestamp, idx, end_timestamp);
            });
      } else {
        if (running_) {
          DoLoop();
        } else {
          DoShutdown();
        }
      }
    } else {
      auto &task = cfg_.pipeline.loop[idx];
      if (timestamp < task.timestamp) {
        timer_.expires_after(
            std::chrono::nanoseconds(task.timestamp - timestamp));
        timer_.async_wait([this, task_tm = task.timestamp, idx,
                           end_timestamp](const asio::error_code &ec) {
          GSCHED_CHECK(!ec) << ec.message();
          DoLoop(task_tm, idx, end_timestamp);
        });
      } else {
        auto &node_ctx = Node2Context(task.node);
        if (node_ctx.free &&
            std::all_of(task.syncs.begin(), task.syncs.end(),
                        [&](const auto &sync) {
                          return Node2Context(sync.node).frame >=
                                 (node_ctx.frame + sync.frame);
                        })) {
          run_cb_(node_ctx.node);
          node_ctx.free = false;
          DoLoop(timestamp, idx + 1,
                 std::max(end_timestamp, node_ctx.wcet + timestamp));
        } else {
          GSCHED_ERROR << node_ctx.node << " can not dispatch"
                       << ", free: " << node_ctx.free;
          timer_.expires_after(std::chrono::microseconds(100));
          timer_.async_wait([this, timestamp, idx,
                             end_timestamp](const asio::error_code &ec) {
            GSCHED_CHECK(!ec) << ec.message();
            DoLoop(timestamp, idx, end_timestamp);
          });
        }
      }
    }
  }
  void DoShutdown(std::uint64_t timestamp = 0, std::size_t idx = 0,
                  std::uint64_t end_timestamp = 0) {
    if (idx >= cfg_.pipeline.shutdown.size()) {
      if (timestamp < end_timestamp) {
        timer_.expires_after(
            std::chrono::nanoseconds(end_timestamp - timestamp));
        timer_.async_wait(
            [this, idx, end_timestamp](const asio::error_code &ec) {
              GSCHED_CHECK(!ec) << ec.message();
              DoShutdown(end_timestamp, idx, end_timestamp);
            });
      } else {
        if (std::all_of(nodes_.begin(), nodes_.end(),
                        [](const auto &n) { return n.free; })) {
          for (auto &node : nodes_) {
            stop_cb_(node.node);
          }
        } else {
          GSCHED_ERROR << "maybe something wrong, cannot stop";
          timer_.expires_after(std::chrono::milliseconds(10));
          timer_.async_wait([this, timestamp, idx,
                             end_timestamp](const asio::error_code &ec) {
            GSCHED_CHECK(!ec) << ec.message();
            DoShutdown(timestamp, idx, end_timestamp);
          });
        }
      }
    } else {
      auto &task = cfg_.pipeline.shutdown[idx];
      if (timestamp < task.timestamp) {
        timer_.expires_after(
            std::chrono::nanoseconds(task.timestamp - timestamp));
        timer_.async_wait([this, task_tm = task.timestamp, idx,
                           end_timestamp](const asio::error_code &ec) {
          GSCHED_CHECK(!ec) << ec.message();
          DoShutdown(task_tm, idx, end_timestamp);
        });
      } else {
        auto &node_ctx = Node2Context(task.node);
        if (node_ctx.free &&
            std::all_of(task.syncs.begin(), task.syncs.end(),
                        [&](const auto &sync) {
                          return Node2Context(sync.node).frame >=
                                 (node_ctx.frame + sync.frame);
                        })) {
          run_cb_(node_ctx.node);
          node_ctx.free = false;
          DoShutdown(timestamp, idx + 1,
                     std::max(end_timestamp, node_ctx.wcet + timestamp));
        } else {
          GSCHED_ERROR << node_ctx.node << " can not dispatch"
                       << ", free: " << node_ctx.free;
          timer_.expires_after(std::chrono::microseconds(100));
          timer_.async_wait([this, timestamp, idx,
                             end_timestamp](const asio::error_code &ec) {
            GSCHED_CHECK(!ec) << ec.message();
            DoShutdown(timestamp, idx, end_timestamp);
          });
        }
      }
    }
  }

public:
  SchedulerPolicy(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), timer_(*ctx_) {}

  void Stop() { running_ = false; }

  void DoAskRun(const std::string &node) {
    if (nodes_.size() < cfg_.nodes.size()) {
      std::uint64_t wcet =
          std::find_if(cfg_.nodes.begin(), cfg_.nodes.end(),
                       [&](const auto &n) { return n.node == node; })
              ->wcet;
      nodes_.emplace_back(NodeContext{node, wcet, 0, true});
      if (nodes_.size() == cfg_.nodes.size()) {
        DoStartup();
      }
    } else {
      DoFree(node);
    }
  }

  template <typename F> void OnRun(F &&f) { run_cb_ = std::forward<F>(f); }
  template <typename F> void OnStop(F &&f) { stop_cb_ = std::forward<F>(f); }
};

} // namespace scheduler_detail

class SchedulerServer {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  scheduler_detail::SchedulerPolicy policy_;

  asio::local::stream_protocol::acceptor acceptor_;

  std::unordered_map<std::string,
                     std::shared_ptr<scheduler_detail::SchedulerEndpoint>>
      node2client_;
  std::size_t barrier_counter_{0};

  template <typename T> void DoBarrier(T client) {
    if (++barrier_counter_ == cfg_.nodes.size()) {
      barrier_counter_ = 0;
      for (auto &&item : node2client_) {
        item.second->OnBarrier([this, client]() { DoBarrier(client); });
        item.second->Reply();
      }
    }
  }

  void DoAccept() {
    acceptor_.async_accept([this](const asio::error_code &ec, auto peer) {
      if (ec == asio::error::operation_aborted) {
        return;
      }
      GSCHED_CHECK(!ec) << ec.message();
      DoAccept();

      auto client =
          scheduler_detail::SchedulerEndpoint::Create(std::move(peer));
      client->StartRecv();
      client->OnConnect([this, client](std::string node) {
        node2client_.emplace(node, client);
        if (node2client_.size() == cfg_.nodes.size()) {
          acceptor_.cancel();
        }

        client->OnBarrier([this, client]() { DoBarrier(client); });
        client->OnAskRun([this, node]() { policy_.DoAskRun(node); });
      });
    });
  }

public:
  SchedulerServer(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), policy_(ctx_, cfg_),
        acceptor_(*ctx_, GSCHED_SERVER_PATH) {
    policy_.OnRun([this](const std::string &node) {
      auto client = node2client_.at(node);
      client->Reply();
      client->OnAskRun([this, node]() { policy_.DoAskRun(node); });
    });
    policy_.OnStop([this](const std::string &node) {
      auto client = node2client_.at(node);
      client->Close();
      client->OnClose([this, node]() { node2client_.erase(node); });
    });
    DoAccept();
  }

  void Stop() { policy_.Stop(); }
};

class SchedulerClient {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;
  const gsched::NodeConfig node_;

  asio::steady_timer timer_;

  std::unique_ptr<Component> comp_;
  std::shared_ptr<scheduler_detail::SchedulerEndpoint> server_;

  template <typename F>
  void DoConnect(asio::local::stream_protocol::endpoint endpoint, F &&cb,
                 int retry = 10) {
    auto server = scheduler_detail::SchedulerEndpoint::Create(ctx_);
    server->Socket().async_connect(
        endpoint, [this, server, endpoint, cb = std::forward<F>(cb),
                   retry](const asio::error_code &ec) mutable {
          if (!ec) {
            cb(ec, server);
          } else {
            if (retry > 0) {
              timer_.expires_after(std::chrono::milliseconds(100));
              timer_.async_wait([this, endpoint, cb = std::forward<F>(cb),
                                 retry](const asio::error_code &ec) mutable {
                GSCHED_CHECK(!ec) << ec.message();
                DoConnect(endpoint, std::forward<F>(cb), retry - 1);
              });
            } else {
              cb(ec, nullptr);
            }
          }
        });
  }

  void DoAskRun() {
    comp_->RunOnce();
    server_->AskRun();
    server_->OnReply([this](int code) {
      GSCHED_CHECK(!code) << "undefined reply code: " << code;
      DoAskRun();
    });
  }

public:
  SchedulerClient(asio::io_context *ctx, gsched::AppConfig cfg,
                  gsched::NodeConfig node)
      : ctx_(ctx), cfg_(std::move(cfg)), node_(std::move(node)), timer_(*ctx_),
        comp_(ComponentRegistry::Instance()->CreateComponent(node_.library,
                                                             node_.component)) {
    comp_->Init(node_.params);
    DoConnect(GSCHED_SERVER_PATH,
              [this](const asio::error_code &ec, auto server) {
                GSCHED_CHECK(!ec) << ec.message();
                server_ = std::move(server);
                server_->StartRecv();
                server_->Connect(node_.node);
                server_->AskRun();
                server_->OnReply([this](int code) {
                  GSCHED_CHECK(!code) << "undefined reply code: " << code;
                  DoAskRun();
                });
                server_->OnClose([this]() { server_->Close(); });
              });
  }
};

} // namespace gsched
