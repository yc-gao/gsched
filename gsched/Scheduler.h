#pragma once
#include <system_error>
#include <unistd.h>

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
#include "gsched/ComponentImpl.h"
#include "gsched/ComponentRegistry.h"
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
  };
};

class SchedulerEndpoint
    : public std::enable_shared_from_this<SchedulerEndpoint> {
  asio::local::stream_protocol::socket sock_;

  // send fields
  // TODO: maybe use packet pool
  std::deque<std::unique_ptr<Packet>> sbuf_;
  std::deque<std::function<void(const asio::error_code &)>> send_cb_;

  // recv fields
  asio::streambuf rbuf_;
  std::function<bool(std::string)> connect_cb_;
  std::function<bool()> barrier_cb_;
  std::function<bool()> askrun_cb_;
  std::function<bool()> close_cb_;
  std::function<bool()> reply_cb_;
  std::function<void(const asio::error_code &)> fault_cb_;

  SchedulerEndpoint(asio::local::stream_protocol::socket sock)
      : sock_(std::move(sock)) {}

public:
  // send
  void StartSend() {
    const Packet *packet = sbuf_.front().get();
    asio::async_write(sock_, asio::buffer(packet, sizeof(Packet)),
                      [this, self = this->shared_from_this()](
                          const asio::error_code &ec, std::size_t) {
                        auto func = std::move(send_cb_.front());
                        sbuf_.pop_front();
                        send_cb_.pop_front();
                        func(ec);
                        if (!ec && sbuf_.size()) {
                          StartSend();
                        }
                      });
  }
  template <typename F>
  void SendPacket(std::unique_ptr<Packet> packet, F &&cb) {
    sbuf_.emplace_back(std::move(packet));
    send_cb_.emplace_back(std::forward<F>(cb));
    if (sbuf_.size() == 1) {
      StartSend();
    }
  }
  template <typename F> void Connect(const std::string &node, F &&cb) {
    GSCHED_CHECK(node.size() <= (sizeof(Packet::node) - 1));
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::CONNECT;
    strncpy(packet->node, node.c_str(), sizeof(Packet::node));
    SendPacket(std::move(packet), std::forward<F>(cb));
  }
  template <typename F> void AskRun(F &&cb) {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::ASKRUN;
    SendPacket(std::move(packet), std::forward<F>(cb));
  }
  template <typename F> void Close(F &&cb) {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::CLOSE;
    SendPacket(std::move(packet), std::forward<F>(cb));
  }
  template <typename F> void Reply(F &&cb) {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::REPLY;
    SendPacket(std::move(packet), std::forward<F>(cb));
  }

  // recv
  void StartRecv() {
    asio::async_read(
        sock_, rbuf_, asio::transfer_at_least(sizeof(Packet) - rbuf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t) {
          if (ec) {
            auto func = std::move(fault_cb_);
            func(ec);
          } else {
            bool flag = true;
            while (flag && rbuf_.size() >= sizeof(Packet)) {
              const Packet *packet =
                  reinterpret_cast<const Packet *>(rbuf_.data().data());
              switch (packet->type) {
              case Packet::CONNECT: {
                auto func = std::move(connect_cb_);
                flag = flag && func(packet->node);
              } break;
              case Packet::BARRIER: {
                auto func = std::move(barrier_cb_);
                flag = flag && func();
              } break;
              case Packet::ASKRUN: {
                auto func = std::move(askrun_cb_);
                flag = flag && func();
              } break;
              case Packet::CLOSE: {
                auto func = std::move(close_cb_);
                flag = flag && func();
              } break;
              case Packet::REPLY: {
                auto func = std::move(reply_cb_);
                flag = flag && func();
              } break;
              default:
                GSCHED_FATAL << "unknown packet type: " << packet->type;
                break;
              }
              rbuf_.consume(sizeof(Packet));
            }
            if (flag) {
              StartRecv();
            }
          }
        });
  }
  template <typename F> void OnFault(F &&cb) {
    fault_cb_ = std::forward<F>(cb);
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
    std::vector<std::map<std::string, NodeConfig::RefEntry>> refs;

    std::int64_t frame; // how many frames have done
    bool free;
  };

  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  asio::steady_timer timer_;

  std::function<void(const std::string &)> run_cb_;
  std::function<void(const std::string &)> stop_cb_;

  std::unordered_map<std::string, NodeContext> node2ctx_;
  std::function<void()> free_cb_;

  bool running_{true};

  void DoFree(const std::string &node) {
    auto &ctx = node2ctx_.at(node);
    ctx.free = true;
    ctx.frame++;
    if (free_cb_) {
      auto f = std::move(free_cb_);
      f();
    }
  }

  template <typename F>
  void DoRun(const std::vector<gsched::PipelineConfig::PipelineEntry> &entries,
             F &&f, std::uint64_t timestamp = 0, std::size_t idx = 0) {
    if (idx >= entries.size()) {
      f();
    } else {
      auto &task = entries[idx];
      if (timestamp < task.timestamp) {
        timer_.expires_after(
            std::chrono::nanoseconds(task.timestamp - timestamp));
        timer_.async_wait([this, &entries, f = std::forward<F>(f),
                           task_tm = task.timestamp,
                           idx](const asio::error_code &ec) mutable {
          GSCHED_CHECK(!ec) << ec.message();
          DoRun(entries, std::forward<F>(f), task_tm, idx);
        });
      } else {
        if (task.node.empty()) {
          DoRun(entries, std::forward<F>(f), timestamp, idx + 1);
        } else {
          auto &node_ctx = node2ctx_.at(task.node);
          if (node_ctx.free &&
              (node_ctx.refs.empty() ||
               std::all_of(
                   node_ctx.refs[node_ctx.frame % node_ctx.refs.size()].begin(),
                   node_ctx.refs[node_ctx.frame % node_ctx.refs.size()].end(),
                   [&](const auto &sync) {
                     return node2ctx_.at(sync.first).frame >
                            ((node_ctx.frame - sync.second.off) /
                                 sync.second.factor * sync.second.pfactor +
                             sync.second.poff);
                   }))) {
            run_cb_(node_ctx.node);
            node_ctx.free = false;
            DoRun(entries, std::forward<F>(f), timestamp, idx + 1);
          } else {
            GSCHED_ERROR << node_ctx.node << " can not dispatch"
                         << ", free: " << node_ctx.free;
            free_cb_ = [this, &entries, f = std::forward<F>(f), timestamp,
                        idx]() mutable {
              DoRun(entries, std::move(f), timestamp, idx);
            };
          }
        }
      }
    }
  }

  void DoStartup() {
    DoRun(cfg_.pipeline.startup, [&]() {
      if (running_) {
        DoLoop();
      } else {
        DoShutdown();
      }
    });
  }
  void DoLoop() {
    DoRun(cfg_.pipeline.loop, [&]() {
      if (running_) {
        DoLoop();
      } else {
        DoShutdown();
      }
    });
  }
  void TryShutdown() {
    if (std::all_of(node2ctx_.begin(), node2ctx_.end(),
                    [](const auto &item) { return item.second.free; })) {
      for (auto &node : node2ctx_) {
        stop_cb_(node.first);
      }
    } else {
      free_cb_ = [this]() { TryShutdown(); };
    }
  }
  void DoShutdown() {
    DoRun(cfg_.pipeline.shutdown, [&]() { TryShutdown(); });
  }

public:
  SchedulerPolicy(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), timer_(*ctx_) {}

  void Stop() { running_ = false; }

  void DoAskRun(const std::string &node) {
    if (node2ctx_.size() < cfg_.nodes.size()) {
      auto &node_cfg =
          *std::find_if(cfg_.nodes.begin(), cfg_.nodes.end(),
                        [&](const auto &item) { return item.node == node; });
      node2ctx_.emplace(
          node, NodeContext{node, node_cfg.wcet, node_cfg.refs, 0, true});
      if (node2ctx_.size() == cfg_.nodes.size()) {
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
  std::error_code ec_;

  void DoAccept() {
    acceptor_.async_accept([this](const asio::error_code &ec, auto peer) {
      if (ec) {
        ec_ = ec;
        return;
      }
      DoAccept();

      auto client =
          scheduler_detail::SchedulerEndpoint::Create(std::move(peer));
      client->OnConnect(
          [this, client = std::weak_ptr<scheduler_detail::SchedulerEndpoint>(
                     client)](std::string node) {
            auto ptr = client.lock();
            node2client_.emplace(node, ptr);
            ptr->OnAskRun([this, node]() {
              policy_.DoAskRun(node);
              return true;
            });

            if (node2client_.size() == cfg_.nodes.size()) {
              acceptor_.cancel();
              for (auto &&item : node2client_) {
                item.second->Reply([this](const asio::error_code &ec) {
                  if (ec) {
                    ec_ = ec;
                    GSCHED_ERROR << "[gsched-server] reply connect failed: "
                                 << ec.message();
                  }
                });
              }
            }
            return true;
          });
      client->StartRecv();
    });
  }

public:
  SchedulerServer(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), policy_(ctx_, cfg_),
        acceptor_(*ctx_, (unlink(GSCHED_SERVER_PATH), GSCHED_SERVER_PATH)) {
    policy_.OnRun([this](const std::string &node) {
      auto client = node2client_.at(node);
      client->OnAskRun([this, node]() {
        policy_.DoAskRun(node);
        return true;
      });
      client->Reply([this](const asio::error_code &ec) {
        if (ec) {
          ec_ = ec;
          GSCHED_ERROR << "[gsched-server] reply askrun failed: "
                       << ec.message();
        }
      });
    });
    policy_.OnStop([this](const std::string &node) {
      auto client = node2client_.at(node);
      client->OnClose([this, node]() {
        node2client_.erase(node);
        return false;
      });
      client->Close([this](const asio::error_code &ec) {
        if (ec) {
          ec_ = ec;
          GSCHED_ERROR << "[gsched-server] close failed: " << ec.message();
        }
      });
    });
    DoAccept();
  }
  std::error_code GetLastError() const { return ec_; }

  void Stop() { policy_.Stop(); }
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
    auto server = scheduler_detail::SchedulerEndpoint::Create(ctx_);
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

  void
  DoAskRunLoop(std::shared_ptr<scheduler_detail::SchedulerEndpoint> server) {
    server->OnReply(
        [this, server = std::weak_ptr<scheduler_detail::SchedulerEndpoint>(
                   server)]() mutable {
          comp_->GetImpl()->PreProc();
          comp_->Proc();
          comp_->GetImpl()->PostProc();
          DoAskRunLoop(server.lock());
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
        GSCHED_SERVER_PATH,
        [this](const asio::error_code &ec,
               std::shared_ptr<scheduler_detail::SchedulerEndpoint> server) {
          if (ec) {
            ec_ = ec;
            return;
          } else {
            server->OnFault([this](const asio::error_code &ec) {
              ec_ = ec;
              GSCHED_ERROR << "[gsched-loader] recv msg from server failed: "
                           << ec.message();
            });
            server->OnClose(
                [server = std::weak_ptr<scheduler_detail::SchedulerEndpoint>(
                     server)]() {
                  server.lock()->Close([](auto &&) {});
                  return false;
                });
            server->StartRecv();

            server->OnReply(
                [this,
                 server = std::weak_ptr<scheduler_detail::SchedulerEndpoint>(
                     server)]() {
                  comp_->GetImpl()->Init(cfg_, node_);
                  DoAskRunLoop(server.lock());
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
