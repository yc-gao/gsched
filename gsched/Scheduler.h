#pragma once
#include <cstring>
#include <deque>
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
    ASKRUN,
  };

  Type type;
  char node[64];
};

class SchedulerEndpoint
    : public std::enable_shared_from_this<SchedulerEndpoint> {
  asio::local::stream_protocol::socket sock_;

  // send fields
  // TODO: maybe use packet pool
  std::deque<std::unique_ptr<Packet>> sbuf_;

  // recv fields
  asio::streambuf rbuf_;

  SchedulerEndpoint(asio::local::stream_protocol::socket sock)
      : sock_(std::move(sock)) {}

  void StartRecv() {
    asio::async_read(
        sock_, rbuf_, asio::transfer_at_least(sizeof(Packet) - rbuf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec) << ec.message();
          while (rbuf_.size() >= sizeof(Packet)) {
            GSCHED_DEFER(rbuf_.consume(sizeof(Packet)));
            const Packet *packet =
                reinterpret_cast<const Packet *>(rbuf_.data().data());
            switch (packet->type) {
            case Packet::CONNECT: {
              // TODO: dispatch
            } break;
            case Packet::ASKRUN: {
              // TODO: dispatch
            } break;
            default:
              GSCHED_FATAL << "unknown packet type: " << packet->type;
              break;
            }
          }
          StartRecv();
        });
  }

  void StartSend() {
    const Packet *packet = sbuf_.front().get();
    asio::async_write(
        sock_, asio::buffer(packet, sizeof(Packet)),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec) << ec.message();
          GSCHED_CHECK(bytes_transferred == sizeof(Packet));
          sbuf_.pop_front();
          if (sbuf_.size()) {
            StartSend();
          }
        });
  }

public:
  void SendPacket(std::unique_ptr<Packet> packet) {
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
  void AskRun() {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::ASKRUN;
    SendPacket(std::move(packet));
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

} // namespace scheduler_detail

class SchedulerServer {
  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  asio::local::stream_protocol::acceptor acceptor_;

  std::unordered_map<std::string,
                     std::shared_ptr<scheduler_detail::SchedulerEndpoint>>
      node2client_;

  void DoAccept() {
    acceptor_.async_accept([this](const asio::error_code &ec,
                                  asio::local::stream_protocol::socket peer) {
      if (ec == asio::error::operation_aborted) {
        return;
      }
      GSCHED_CHECK(!ec) << ec.message();
      if (!ec) {
        auto client =
            scheduler_detail::SchedulerEndpoint::Create(std::move(peer));
        // TODO:
      }
    });
  }

public:
  SchedulerServer(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), acceptor_(*ctx_, GSCHED_SERVER_PATH) {
    DoAccept();
  }

  void Stop() {
    // TODO: impl
  }
  template <typename F> void OnStop(F &&cb) {
    (void)cb;
    // TODO: impl
  }
  bool Stopped() const {
    return false;
    // TODO: impl
  }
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
                if (ec == asio::error::operation_aborted) {
                  return;
                }
                GSCHED_CHECK(!ec) << ec.message();
                DoConnect(endpoint, std::forward<F>(cb), retry - 1);
              });
            } else {
              cb(ec, nullptr);
            }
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
          // TODO: deal with ec
          server_ = std::move(server);
          server_->Connect(node_.node);
          server_->AskRun();
          // TODO: run callbak
        });
  }
  void Stop() {
    // TODO: impl
  }
  template <typename F> void OnStop(F &&cb) {
    (void)cb;
    // TODO: impl
  }
  bool Stopped() const {
    return false;
    // TODO: impl
  }
};

} // namespace gsched
