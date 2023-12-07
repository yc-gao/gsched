#pragma once
#include <memory>

#include <asio.hpp>
#include <boost/signals2.hpp>

#include "gsched/support/logging.h"

namespace gsched {

template <typename Protocol>
class SchedulerProxy
    : public std::enable_shared_from_this<SchedulerProxy<Protocol>> {
  using self_type = SchedulerProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  struct Packet {
    enum class PacketType { NONE, CONNECT, ASKRUN, NODE, DISCONNECT, COUNT };
    PacketType type;
    char node[64]; // terminated by zero
  };

  struct andop {
    using result_type = bool;
    template <typename InputIterator>
    bool operator()(InputIterator first, InputIterator last) const {
      bool ret = true;
      while (first != last) {
        ret = ret && *first++;
      }
      return ret;
    }
  };

  typename Protocol::socket sock_;

  asio::streambuf rbuf_;
  asio::streambuf wbuf_;

  boost::signals2::signal<void(const asio::error_code &)> failure_cb_;
  boost::signals2::signal<bool(), andop> connect_cb_;
  boost::signals2::signal<bool(), andop> askrun_cb_;
  boost::signals2::signal<void()> disconnect_cb_;

  bool closed_{false};
  std::string node_;

  SchedulerProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}
  SchedulerProxy(asio::io_context &ctx) : sock_(ctx) {}

public:
  void DispatchPacket() {
    bool flag = false;

    auto buf = rbuf_.data();
    const Packet *packet = reinterpret_cast<const Packet *>(buf.data());
    switch (packet->type) {
    case Packet::PacketType::CONNECT:
      flag = connect_cb_();
      break;
    case Packet::PacketType::ASKRUN:
      flag = askrun_cb_();
      break;
    case Packet::PacketType::NODE:
      node_ = std::string(packet->node);
      flag = true;
      break;
    case Packet::PacketType::DISCONNECT:
      disconnect_cb_();
      break;
    default:
      GSCHED_LOG(ERROR) << "unknown packet type";
      failure_cb_(asio::error::fault);
      break;
    }

    rbuf_.consume(sizeof(Packet));
    if (flag) {
      StartRecvLoop();
    }
  }

  void StartRecvLoop() {
    if (rbuf_.size() >= sizeof(Packet)) {
      DispatchPacket();
      return;
    }
    asio::async_read(
        sock_, rbuf_, asio::transfer_at_least(sizeof(Packet) - rbuf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
          if (error) {
            GSCHED_LOG(ERROR) << "socket Recv failed, msg: " << error.message();
            failure_cb_(error);
          } else {
            StartRecvLoop();
          }
        });
  }

  template <typename F> void OnFailure(F &&cb) {
    failure_cb_.connect(std::forward<F>(cb));
  }
  template <typename F> void OnConnect(F &&cb) {
    connect_cb_.connect(std::forward<F>(cb));
  }
  template <typename F> void OnAskRun(F &&cb) {
    askrun_cb_.connect(std::forward<F>(cb));
  }
  template <typename F> void OnDisconnect(F &&cb) {
    disconnect_cb_.connect(std::forward<F>(cb));
  }

  void StartSendLoop() {
    auto buf = wbuf_.data();
    asio::async_write(
        sock_, buf,
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
          if (error) {
            GSCHED_LOG(ERROR) << "socket send failed, msg: " << error.message();
            failure_cb_(error);
          } else {
            wbuf_.consume(bytes_transferred);
            if (wbuf_.size()) {
              StartSendLoop();
            }
          }
        });
  }

  void SendRaw(const void *addr, std::size_t size) {
    if (!closed_) {
      auto buf = wbuf_.prepare(size);
      std::memcpy(buf.data(), addr, size);
      wbuf_.commit(size);

      if (wbuf_.size() == size) {
        StartSendLoop();
      }
    }
  }

  void SendConnect() {
    Packet p{Packet::PacketType::CONNECT};
    SendRaw(&p, sizeof(p));
  }
  void SendAskRun() {
    Packet p{Packet::PacketType::ASKRUN};
    SendRaw(&p, sizeof(p));
  }
  void SendNode() {
    GSCHED_CHECK(node_.size() <= sizeof(Packet::node) - 1)
        << "node size overflow";
    auto size = node_.size();
    Packet p{Packet::PacketType::NODE};
    std::memcpy(p.node, node_.data(), size);
    p.node[size] = '\0';
    SendRaw(&p, sizeof(p));
  }
  void SendDisconnect() {
    Packet p{Packet::PacketType::DISCONNECT};
    SendRaw(&p, sizeof(p));
  }
  void Close() {
    SendDisconnect();
    closed_ = true;
  }

  void SetNode(std::string node) { node_ = std::move(node); }
  std::string GetNode() { return node_; }

  typename Protocol::socket &Socket() { return sock_; }

  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

} // namespace gsched
