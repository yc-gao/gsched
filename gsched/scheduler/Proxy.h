#pragma once

#include <cstddef>
#include <memory>

#include "asio/completion_condition.hpp"
#include "asio/error.hpp"
#include "asio/read.hpp"
#include "asio/streambuf.hpp"
#include "asio/write.hpp"
#include <boost/signals2.hpp>

#include "gsched/logging.h"

namespace gsched {

namespace scheduler_detail {

struct Packet {
  enum PacketType { NONE, CONNECT, DISCONNECT, ASKRUN, COUNT };
  PacketType type;
  char node[64];
};

template <typename Protocol>
class BaseProxy : public std::enable_shared_from_this<BaseProxy<Protocol>> {
  using pointer_type = std::shared_ptr<BaseProxy>;

  typename Protocol::socket sock_;
  asio::streambuf rbuf_;
  asio::streambuf wbuf_;

  boost::signals2::signal<void(std::string)> conn_cb_;
  boost::signals2::signal<void()> disconn_cb_;
  boost::signals2::signal<void()> askrun_cb_;

  BaseProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}

public:
  void StartRecv() {
    if (rbuf_.size() >= sizeof(Packet)) {
      bool flag{true};
      const Packet *packet =
          reinterpret_cast<const Packet *>(rbuf_.data().data());
      switch (packet->type) {
      case Packet::CONNECT:
        conn_cb_(std::string(packet->node));
        break;
      case Packet::DISCONNECT:
        disconn_cb_();
        flag = false;
        break;
      case Packet::ASKRUN:
        askrun_cb_();
        break;
      default:
        GSCHED_CHECK(false);
        break;
      }
      rbuf_.consume(sizeof(Packet));
      if (flag) {
        StartRecv();
      }
    } else {
      asio::async_read(
          sock_, rbuf_,
          asio::transfer_at_least(sizeof(scheduler_detail::Packet) -
                                  rbuf_.size()),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec == asio::error::eof) {
              return;
            }
            GSCHED_CHECK(!ec) << "msg: " << ec.message();
            StartRecv();
          });
    }
  }
  template <typename F> void OnConnect(F &&cb) {
    conn_cb_.connect(std::forward<F>(cb));
  }
  template <typename F> void OnDisconnect(F &&cb) {
    disconn_cb_.connect(std::forward<F>(cb));
  }
  template <typename F> void OnAskrun(F &&cb) {
    askrun_cb_.connect(std::forward<F>(cb));
  }

  void StartSend() {
    asio::async_write(
        sock_, wbuf_,
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec) << "msg: " << ec.message();
          if (wbuf_.size()) {
            StartSend();
          }
        });
  }

  void SendRaw(const void *data, std::size_t size) {
    auto buf = wbuf_.prepare(size);
    std::memcpy(buf.data(), data, size);
    wbuf_.commit(size);
    if (wbuf_.size() == size) {
      StartSend();
    }
  }

  void SendConnect(const std::string &node) {
    Packet packet{Packet::CONNECT};
    GSCHED_CHECK(node.size() + 1 <= sizeof(Packet::node));
    std::memcpy(packet.node, node.data(), node.size());
    packet.node[node.size()] = '\0';
    SendRaw(&packet, sizeof(packet));
  }
  void SendDisconnect() {
    Packet packet{Packet::DISCONNECT};
    SendRaw(&packet, sizeof(packet));
  }
  void SendAskrun() {
    Packet packet{Packet::ASKRUN};
    SendRaw(&packet, sizeof(packet));
  }

  typename Protocol::socket &Socket() { return sock_; }
  static pointer_type Create(typename Protocol::socket sock) {
    return pointer_type(new BaseProxy(std::move(sock)));
  }
};

} // namespace scheduler_detail
} // namespace gsched
