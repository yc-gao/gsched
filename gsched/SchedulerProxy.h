#pragma once
#include <memory>

#include <asio.hpp>
#include <boost/signals2.hpp>

#include "logging.h"

namespace gsched {

template <typename Protocol>
class SchedulerProxy
    : public std::enable_shared_from_this<SchedulerProxy<Protocol>> {
  using self_type = SchedulerProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  struct Packet {
    enum class PacketType {
      NONE,
      CONNECT,
      ASKRUN,
      IDENTITY,
      DISCONNECT,
      COUNT
    };
    PacketType type;
    char identity[64]; // terminated by zero
  };

  struct andop {
    using result_type = bool;
    template <typename InputIterator>
    bool operator()(InputIterator first, InputIterator last) const {
      bool ret = true;
      if (first == last) {
        return ret;
      }
      ret = ret && *first++;
      while (first != last) {
        ret = ret && *first;
        ++first;
      }
      return ret;
    }
  };

  typename Protocol::socket sock_;

  bool closed_{false};

  asio::streambuf rbuf_;
  asio::streambuf wbuf_;

  boost::signals2::signal<void(const asio::error_code &)> failure_cb_;
  boost::signals2::signal<bool(), andop> connect_cb_;
  boost::signals2::signal<bool(), andop> askrun_cb_;
  boost::signals2::signal<void()> disconnect_cb_;

  std::string identity_;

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
    case Packet::PacketType::IDENTITY:
      identity_ = std::string(packet->identity);
      flag = true;
      break;
    case Packet::PacketType::DISCONNECT:
      disconnect_cb_();
      break;
    default:
      LOG(ERROR)
          << "SchedulerProxy DispatchPacket failed, unknown packet type: "
          << static_cast<int>(packet->type);
      failure_cb_(asio::error::fault);
      break;
    }

    rbuf_.consume(sizeof(Packet));
    if (flag) {
      StartRecv();
    }
  }

  void StartSend() {
    auto buf = wbuf_.data();
    asio::async_write(
        sock_, buf,
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
          if (error) {
            LOG(ERROR) << "SchedulerProxy Send failed, msg: "
                       << error.message();
            failure_cb_(error);
          } else {
            wbuf_.consume(bytes_transferred);
            if (wbuf_.size()) {
              StartSend();
            }
          }
        });
  }
  void StartRecv() {
    if (rbuf_.size() >= sizeof(Packet)) {
      DispatchPacket();
    } else {
      asio::async_read(
          sock_, rbuf_, asio::transfer_at_least(sizeof(Packet) - rbuf_.size()),
          [this, self = this->shared_from_this()](
              const asio::error_code &error, std::size_t bytes_transferred) {
            if (error) {
              LOG(ERROR) << "SchedulerProxy Recv failed, msg: "
                         << error.message();
              failure_cb_(error);
            } else {
              DispatchPacket();
            }
          });
    }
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

  void SendRaw(const void *addr, std::size_t size) {
    if (!closed_) {
      auto buf = wbuf_.prepare(size);
      std::memcpy(buf.data(), addr, size);
      wbuf_.commit(size);

      if (wbuf_.size() <= size) {
        StartSend();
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
  void SendIdentity() {
    CHECK(identity_.size() <= sizeof(Packet::identity) - 1)
        << "identity size overflow";
    auto size = identity_.size();
    Packet p{Packet::PacketType::IDENTITY};
    std::memcpy(p.identity, identity_.data(), size);
    p.identity[size] = '\0';
    SendRaw(&p, sizeof(p));
  }
  void SendDisconnect() {
    Packet p{Packet::PacketType::DISCONNECT};
    SendRaw(&p, sizeof(p));
    closed_ = true;
  }
  void Close() { SendDisconnect(); }

  void SetIdentity(std::string identity) { identity_ = std::move(identity); }
  std::string GetIdentity() { return identity_; }

  typename Protocol::socket &Socket() { return sock_; }

  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

} // namespace gsched
