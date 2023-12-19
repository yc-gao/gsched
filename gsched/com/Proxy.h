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
#include "gsched/Promise.h"
#include "gsched/logging.h"

namespace gsched {
namespace comm_detail {

struct Packet {
  enum PacketType { NONE, CONNECT, DATA, COUNT };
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
  Packet rpack_;
  std::deque<std::pair<Packet, ChannelBuffer::Slice>> wqueue_;
  std::size_t count_{0};
  Promise<> sync_;

  std::function<void()> conn_cb_;
  std::function<ChannelBuffer::Slice(const std::string &, std::size_t)>
      alloc_cb_;
  std::function<void(const std::string &, ChannelBuffer::Slice)> commit_cb_;

  std::string node_;

  BaseProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}
  BaseProxy(asio::io_context &ctx) : sock_(ctx) {}

public:
  void StartRecv() {
    asio::async_read(
        sock_, asio::buffer(&rpack_, sizeof(rpack_)),
        asio::transfer_exactly(sizeof(rpack_)),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec && !bytes_transferred) {
            return;
          }
          GSCHED_CHECK(!ec) << "msg: " << ec.message()
                            << ", bytes: " << bytes_transferred << std::endl;
          switch (rpack_.type) {
          case Packet::CONNECT: {
            node_ = std::string(rpack_.node);
            conn_cb_();
            StartRecv();
          } break;
          case Packet::DATA: {
            if (rpack_.size) {
              auto buf = alloc_cb_(rpack_.channel, rpack_.size);
              asio::async_read(sock_, asio::buffer(buf.data(), buf.size()),
                               asio::transfer_exactly(buf.size()),
                               [this, buf, self = this->shared_from_this()](
                                   const asio::error_code &ec,
                                   std::size_t bytes_transferred) {
                                 GSCHED_CHECK(!ec);
                                 commit_cb_(rpack_.channel, std::move(buf));
                                 count_++;
                                 SendData(rpack_.channel, {});
                                 StartRecv();
                               });
            } else {
              count_--;
              if (!count_ && !sync_.Resolved()) {
                sync_.Resolve();
              }
              StartRecv();
            }
          } break;
          default:
            GSCHED_CHECK(false);
            break;
          }
        });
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
    if (wqueue_.empty()) {
      return;
    }
    const auto &item = wqueue_.front();
    asio::async_write(
        sock_, asio::buffer(&std::get<0>(item), sizeof(Packet)),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          GSCHED_CHECK(!ec) << "msg: " << ec.message()
                            << ", bytes: " << bytes_transferred << std::endl;
          const ChannelBuffer::Slice &slice = std::get<1>(wqueue_.front());
          if (slice) {
            asio::async_write(sock_, asio::buffer(slice.data(), slice.size()),
                              [this, self = this->shared_from_this(),
                               slice](const asio::error_code &ec,
                                      std::size_t bytes_transferred) {
                                GSCHED_CHECK(!ec);
                                wqueue_.pop_front();
                                StartSend();
                              });
          } else {
            wqueue_.pop_front();
            StartSend();
          }
        });
  }

  void SendConnect() {
    Packet packet{Packet::CONNECT};
    GSCHED_CHECK(node_.size() + 1 <= sizeof(Packet::node));
    std::memcpy(packet.node, node_.data(), node_.size());
    packet.node[node_.size()] = '\0';
    wqueue_.emplace_back(std::move(packet), ChannelBuffer::Slice());
    if (wqueue_.size() == 1) {
      StartSend();
    }
  }
  void SendData(const std::string &channel, ChannelBuffer::Slice slice) {
    Packet packet{Packet::DATA};
    GSCHED_CHECK(channel.size() + 1 <= sizeof(Packet::node));
    std::memcpy(packet.channel, channel.data(), channel.size());
    packet.channel[channel.size()] = '\0';
    packet.size = slice.size();
    wqueue_.emplace_back(std::move(packet), std::move(slice));
    if (wqueue_.size() == 1) {
      StartSend();
    }
  }

  Promise<> Sync() {
    sync_ = Promise<>();
    if (!count_) {
      sync_.Resolve();
    }
    return sync_;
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
