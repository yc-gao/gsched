#pragma once
#include <cstring>
#include <deque>
#include <functional>
#include <memory>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"
#include "asio/read.hpp"
#include "asio/streambuf.hpp"
#include "asio/write.hpp"

#include "error_code.h"
#include "logging.h"

namespace gsched {

struct Packet {
  enum Type {
    CONNECT,
    ASKRUN,
    CLOSE,
    REPLY,
  };

  Type type;
  union {
    char node[64];     // for CONNECT type
    std::int64_t code; // for reply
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
  std::function<bool()> askrun_cb_;
  std::function<bool()> close_cb_;
  std::function<bool(std::int64_t)> reply_cb_;
  std::function<void(const asio::error_code &)> fault_cb_;

  SchedulerEndpoint(asio::local::stream_protocol::socket sock)
      : sock_(std::move(sock)) {}

public:
  // send
  void StartSend() {
    const Packet *packet = sbuf_.front().get();
    asio::async_write(sock_, asio::buffer(packet, sizeof(Packet)),
                      [this, self = shared_from_this()](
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
    if (node.size() > sizeof(Packet::node) - 1) {
      cb(std::make_error_code(gsched_errc::channel_overflow));
      return;
    }
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::CONNECT;
    std::strncpy(packet->node, node.c_str(), sizeof(Packet::node));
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
  template <typename F> void Reply(std::int64_t code, F &&cb) {
    auto packet = std::make_unique<Packet>();
    packet->type = Packet::REPLY;
    packet->code = code;
    SendPacket(std::move(packet), std::forward<F>(cb));
  }

  // recv
  void StartRecv() {
    asio::async_read(
        sock_, rbuf_, asio::transfer_at_least(sizeof(Packet) - rbuf_.size()),
        [this, self = shared_from_this()](const asio::error_code &ec,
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
                flag = flag && func(packet->code);
              } break;
              default: {
                GSCHED_ERROR << "unknown packet type: " << packet->type;
                auto func = std::move(fault_cb_);
                func(std::make_error_code(gsched_errc::recv_unkown_msg));
                flag = false;
              } break;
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

} // namespace gsched
