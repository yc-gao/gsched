#pragma once
#include <vector>

#include <asio.hpp>
#include <boost/signals2.hpp>

#include "common.h"

namespace gsched {

namespace {

template <typename S, typename C, typename F1, typename F2>
void Recv(S &s, C &c, F1 &&resolve, F2 &&reject) {
  asio::async_read(
      s, asio::buffer(c), asio::transfer_exactly(c.size()),
      [&c, resolve = std::forward<F1>(resolve),
       reject = std::forward<F2>(reject)](const asio::error_code &error,
                                          std::size_t bytes_transferred) {
        if (error || bytes_transferred != c.size()) {
          reject();
        } else {
          resolve();
        }
      });
}
template <typename S, typename C, typename F1, typename F2>
void RecvPacket(S &s, C &c, F1 &&resolve, F2 &&reject) {
  c.resize(sizeof(Packet::Header));
  Recv(
      s, c,
      [&s, &c, resolve, reject]() {
        Packet::Header header = *reinterpret_cast<Packet::Header *>(c.data());
        c.resize(header.size);
        Recv(
            s, c,
            [&c, resolve, header]() {
              resolve(header.type, header.size, c.data());
            },
            reject);
      },
      reject);
}

} // namespace

template <typename Protocol, typename Inhert> class EventLoop {
  using pointer_type = std::shared_ptr<Inhert>;

  asio::io_context &ctx_;
  typename Protocol::socket &socket_;

  std::vector<char> rbuf_;
  asio::streambuf wbuf_;

  int status_{0};

public:
  EventLoop(asio::io_context &ctx, typename Protocol::socket &socket)
      : ctx_(ctx), socket_(socket) {}

  void ReadLoop() {
    RecvPacket(
        socket_, rbuf_,
        [this, self = RefSelf()](Packet::PacketType type, std::size_t size,
                                 const void *buf) {
          DispatchPacket(type, size, buf);
        },
        [this, self = RefSelf()]() { OnFailure(); });
  }

  void WriteLoop() {
    asio::async_write(socket_, wbuf_.data(), asio::transfer_all(),
                      [this, self = RefSelf()](const asio::error_code &error,
                                               std::size_t bytes_transferred) {
                        if (error) {
                          OnFailure();
                        } else {
                          wbuf_.consume(bytes_transferred);
                          if (wbuf_.size()) {
                            WriteLoop();
                          }
                        }
                      });
  }

  void DispatchPacket(Packet::PacketType type, std::size_t size,
                      const void *buf) {
    switch (type) {
    case Packet::PacketType::CONNECT:
      OnConnect(size, buf);
      break;
    case Packet::PacketType::FIRE:
      OnFire(size, buf);
      break;
    case Packet::PacketType::ASKRUN:
      OnAskRun(size, buf);
      break;
    case Packet::PacketType::DISCONNECT:
      OnDisconnect(size, buf);
      break;
    default:
      OnFailure();
      break;
    }
  }

  virtual void OnFailure() { status_ = -1; }
  virtual void OnConnect(std::size_t size, const void *buf) { ReadLoop(); }
  virtual void OnFire(std::size_t size, const void *buf) { ReadLoop(); }
  virtual void OnAskRun(std::size_t size, const void *buf) { ReadLoop(); }
  virtual void OnDisconnect(std::size_t size, const void *buf) { status_ = 1; }

  virtual pointer_type RefSelf() = 0;
  int Status() const { return status_; }

  void Close() {
    SendDisconnect();
    status_ = 1;
  }

  template <typename T> void SendPacket(const T &packet) {
    if (status_) {
      return;
    }
    auto init_size = wbuf_.size();
    std::ostream os(&wbuf_);

    Packet::Header header;
    header.type = T::packet_type;
    header.size = sizeof(packet);
    os.write(reinterpret_cast<const char *>(&header), sizeof(header));

    os.write(reinterpret_cast<const char *>(&packet), sizeof(packet));

    if (!init_size) {
      WriteLoop();
    }
  }

  void SendConnect() { SendPacket(Packet::ConnectRequest()); }
  void SendAskRun() { SendPacket(Packet::AskRunRequest()); }
  void SendFire(const Packet::FireRequest &packet) { SendPacket(packet); }
  void SendDisconnect() { SendPacket(Packet::DisconnectRequest()); }
};

template <typename Protocol, typename Inhert>
class SchedulerProxy : public EventLoop<Protocol, Inhert> {
  using eventloop = EventLoop<Protocol, Inhert>;
  using pointer_type = std::shared_ptr<Inhert>;

  boost::signals2::signal<void()> failure_cb_;
  boost::signals2::signal<void(std::size_t size, const void *buf)> connect_cb_;
  boost::signals2::signal<void(std::size_t size, const void *buf)> fire_cb_;
  boost::signals2::signal<void(std::size_t size, const void *buf)> askrun_cb_;
  boost::signals2::signal<void(std::size_t size, const void *buf)>
      disconnect_cb_;

public:
  SchedulerProxy(asio::io_context &ctx, typename Protocol::socket &socket)
      : eventloop(ctx, socket) {}

  void OnFailure(std::function<void()> func) {
    failure_cb_.connect(std::move(func));
  }
  void OnConnect(std::function<void(std::size_t, const void *)> func) {
    connect_cb_.connect(std::move(func));
  }
  void OnFire(std::function<void(std::size_t, const void *)> func) {
    fire_cb_.connect(std::move(func));
  }
  void OnAskRun(std::function<void(std::size_t, const void *)> func) {
    askrun_cb_.connect(std::move(func));
  }
  void OnDisconnect(std::function<void(std::size_t, const void *)> func) {
    disconnect_cb_.connect(std::move(func));
  }

  void OnFailure() {
    failure_cb_();
    eventloop::OnFailure();
  }

  void OnConnect(std::size_t size, const void *buf) {
    connect_cb_(size, buf);
    eventloop::OnConnect(size, buf);
  }

  void OnFire(std::size_t size, const void *buf) {
    fire_cb_(size, buf);
    eventloop::OnFire(size, buf);
  }

  void OnAskRun(std::size_t size, const void *buf) {
    askrun_cb_(size, buf);
    eventloop::OnAskRun(size, buf);
  }

  void OnDisconnect(std::size_t size, const void *buf) {
    disconnect_cb_(size, buf);
    eventloop::OnDisconnect(size, buf);
  }
};

} // namespace gsched
