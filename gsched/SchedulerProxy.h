#pragma once
#include <memory>

#include <asio.hpp>
#include <boost/signals2.hpp>

namespace gsched {

template <typename Protocol>
class SchedulerProxy
    : public std::enable_shared_from_this<SchedulerProxy<Protocol>> {
  using self_type = SchedulerProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  struct Packet {
    enum class PacketType { NONE, CONNECT, DISCONNECT, COUNT };
    PacketType type;
  };

  typename Protocol::socket sock_;

  asio::streambuf rbuf_;
  asio::streambuf wbuf_;

  boost::signals2::signal<void(const asio::error_code &)> failure_cb_;

  SchedulerProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}

public:
  void DispatchPacket() {
    auto buf = rbuf_.data();
    const Packet *packet = reinterpret_cast<const Packet *>(buf.data());
    switch (packet->type) {
    case Packet::PacketType::CONNECT:
      break;
    case Packet::PacketType::DISCONNECT:
      break;
    default:
      failure_cb_(asio::error::fault);
      break;
    }
  }

  void StartSend() {
    auto buf = wbuf_.data();
    asio::async_write(
        sock_, buf,
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
          if (error) {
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
              failure_cb_(error);
            } else {
              DispatchPacket();
            }
          });
    }
  }

  template <typename F> void OnConnect(F &&cb) {}
  template <typename F> void OnDisconnect(F &&cb) {}

  void SendRaw(const void *addr, std::size_t size) {
    auto buf = wbuf_.prepare(size);
    std::memcpy(buf.data(), addr, size);
    wbuf_.commit(size);

    if (wbuf_.size() > size) {
      StartSend();
    }
  }

  void SendConnect() {
    Packet p{Packet::PacketType::CONNECT};
    SendRaw(&p, sizeof(p));
  }

  void SendDisconnect() {
    Packet p{Packet::PacketType::DISCONNECT};
    SendRaw(&p, sizeof(p));
  }

  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

} // namespace gsched
