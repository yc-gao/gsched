#pragma once

#include <memory>

#include "asio/io_context.hpp"
#include "asio/read.hpp"
#include "asio/streambuf.hpp"
#include "asio/write.hpp"

#include "gsched/logging.h"

namespace gsched {
namespace comm_detail {

struct Packet {
  enum PacketType { NONE, CONNECT, DISCONNECT, NODE, DATA, COUNT };
  PacketType type;
  union {
    struct {
      char node[64];
    };
    struct {
      char channel[64];
      std::size_t size;
    };
  };
};

template <typename Protocol>
class BaseProxy : public std::enable_shared_from_this<BaseProxy<Protocol>> {
  using pointer_type = std::shared_ptr<BaseProxy>;

  typename Protocol::socket sock_;
  asio::streambuf rbuf_;
  asio::streambuf wbuf_;

  std::function<bool()> conn_cb_;
  std::function<void()> disconn_cb_;

  std::string node_;

  BaseProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}
  BaseProxy(asio::io_context &ctx) : sock_(ctx) {}

public:
  void StartRecv() {
    if (rbuf_.size() >= sizeof(Packet)) {
      const Packet *packet =
          reinterpret_cast<const Packet *>(rbuf_.data().data());
      switch (packet->type) {
      case Packet::CONNECT: {
        rbuf_.consume(sizeof(Packet));
        if (conn_cb_()) {
          StartRecv();
        }

      } break;
      case Packet::DISCONNECT:
        rbuf_.consume(sizeof(Packet));
        disconn_cb_();
        break;
      case Packet::NODE:
        node_ = std::string(packet->node);
        rbuf_.consume(sizeof(Packet));
        StartRecv();
        break;
      case Packet::DATA: {
        // auto buf = Alloc(packet->channel, packet->size);
        // rbuf_.consume(sizeof(Packet));
        // asio::async_read(sock_, asio::buffer(buf.data(), buf.size()),
        //                  asio::transfer_exactly(buf.size()),
        //                  [this, buf](const asio::error_code &ec,
        //                              std::size_t bytes_transferred) {
        //                    GSCHED_CHECK(!ec);
        //                    StartRecv();
        //                  });
      } break;
      default:
        GSCHED_CHECK(false);
        break;
      }
    } else {
      asio::async_read(
          sock_, rbuf_, asio::transfer_at_least(sizeof(Packet) - rbuf_.size()),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec == asio::error::eof) {
              return;
            }
            GSCHED_CHECK(!ec);
            StartRecv();
          });
    }
  }

  template <typename F> void OnConnect(F &&cb) {
    conn_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnDisconnect(F &&cb) {
    disconn_cb_ = std::forward<F>(cb);
  }

  void StartSend() {
    asio::async_write(
        sock_, wbuf_,
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec);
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

  void SendConnect() {
    Packet packet{Packet::CONNECT};
    SendRaw(&packet, sizeof(packet));
  }
  void SendDisconnect() {
    Packet packet{Packet::DISCONNECT};
    SendRaw(&packet, sizeof(packet));
  }
  void SendNode() {
    Packet packet{Packet::NODE};
    GSCHED_CHECK(node_.size() + 1 <= sizeof(Packet::node));
    std::memcpy(packet.node, node_.data(), node_.size());
    packet.node[node_.size()] = '\0';
    SendRaw(&packet, sizeof(packet));
  }

  std::string Node() const { return node_; }
  void Node(std::string node) { node_ = std::move(node); }

  typename Protocol::socket &Socket() { return sock_; }
  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new BaseProxy(std::forward<Args>(args)...));
  }
};

} // namespace comm_detail
} // namespace gsched
