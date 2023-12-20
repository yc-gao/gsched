#pragma once

#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <utility>

#include "asio/error.hpp"
#include "asio/error_code.hpp"
#include "asio/io_context.hpp"
#include "asio/read.hpp"
#include "asio/streambuf.hpp"
#include "asio/write.hpp"

#include "ChannelBuffer.h"
#include "gsched/logging.h"
#include "gsched/utils/Promise.h"

namespace gsched {
namespace comm_detail {

struct Packet {
  enum PacketType { NONE, CONNECT, DISCONNECT, DATA, COUNT };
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
  std::deque<ChannelBuffer::Slice> slices_;

  std::uint64_t counter_{0};
  Promise<> sync_;

  std::function<void(std::string)> conn_cb_;

  std::function<ChannelBuffer::Slice(const std::string &, std::size_t)>
      alloc_cb_;
  std::function<void(const std::string &, ChannelBuffer::Slice)> commit_cb_;

  BaseProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}
  BaseProxy(asio::io_context &ctx) : sock_(ctx) {}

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
        flag = false;
        break;
      case Packet::DATA: {
        if (packet->size) {
          auto buf = alloc_cb_(packet->channel, packet->size);
          asio::async_read(
              sock_, asio::buffer(buf.data(), buf.size()),
              asio::transfer_exactly(buf.size()),
              [this, buf, channel = std::string(packet->channel),
               self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
                GSCHED_CHECK(!ec) << "msg: " << ec.message();
                commit_cb_(channel, buf);
                SendData(channel, {});
                StartRecv();
              });
          flag = false;
        } else {
          counter_--;
          if (!counter_ && !sync_.Resolved()) {
            sync_.Resolve();
          }
        }
      } break;
      default:
        GSCHED_CHECK(false) << "type: " << packet->type << std::endl;
        break;
      }
      rbuf_.consume(sizeof(Packet));
      if (flag) {
        StartRecv();
      }
    } else {
      asio::async_read(
          sock_, rbuf_, asio::transfer_at_least(sizeof(Packet) - rbuf_.size()),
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
    conn_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnAlloc(F &&cb) {
    alloc_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnCommit(F &&cb) {
    commit_cb_ = std::forward<F>(cb);
  }

  void StartSend() {
    GSCHED_CHECK(wbuf_.size() >= sizeof(Packet));
    const Packet *packet =
        reinterpret_cast<const Packet *>(wbuf_.data().data());
    asio::async_write(
        sock_, asio::buffer(packet, sizeof(Packet)),
        [this, type = packet->type, self = this->shared_from_this()](
            const asio::error_code &ec, std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec) << "msg: " << ec.message();
          if (type == Packet::DATA) {
            GSCHED_CHECK(slices_.size());
            auto slice = slices_.front();
            if (slice.size()) {
              asio::async_write(sock_, asio::buffer(slice.data(), slice.size()),
                                [this, slice, self = this->shared_from_this()](
                                    const asio::error_code &ec,
                                    std::size_t bytes_transferred) {
                                  GSCHED_CHECK(!ec) << "msg: " << ec.message();
                                  wbuf_.consume(sizeof(Packet));
                                  slices_.pop_front();
                                  counter_++;
                                  if (wbuf_.size()) {
                                    StartSend();
                                  }
                                });
            } else {
              wbuf_.consume(sizeof(Packet));
              if (wbuf_.size()) {
                StartSend();
              }
            }
          } else {
            wbuf_.consume(sizeof(Packet));
            if (wbuf_.size()) {
              StartSend();
            }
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
  void SendData(const std::string &channel, ChannelBuffer::Slice slice) {
    Packet packet{Packet::DATA};
    GSCHED_CHECK(channel.size() + 1 <= sizeof(Packet::node));
    std::memcpy(packet.channel, channel.data(), channel.size());
    packet.channel[channel.size()] = '\0';
    packet.size = slice.size();

    slices_.push_back(std::move(slice));

    SendRaw(&packet, sizeof(packet));
  }

  Promise<> Sync() {
    sync_ = Promise<>();
    if (!counter_) {
      sync_.Resolve();
    }
    return sync_;
  }

  typename Protocol::socket &Socket() { return sock_; }
  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new BaseProxy(std::forward<Args>(args)...));
  }
};

} // namespace comm_detail
} // namespace gsched
