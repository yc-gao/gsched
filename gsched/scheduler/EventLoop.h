#pragma once
#include <iostream>
#include <memory>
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
        if (error) {
          reject(error);
        } else if (bytes_transferred != c.size()) {
          reject(asio::error::basic_errors::broken_pipe);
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
        [this, self = RefSelf()](const asio::error_code &error) {
          OnFailure(error);
        });
  }

  void WriteLoop() {
    asio::async_write(socket_, wbuf_.data(), asio::transfer_all(),
                      [this, self = RefSelf()](const asio::error_code &error,
                                               std::size_t bytes_transferred) {
                        if (error) {
                          OnFailure(error);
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
      if (OnConnect(size, buf)) {
        ReadLoop();
      }
      break;
    case Packet::PacketType::FIRE:
      if (OnFire(size, buf)) {
        ReadLoop();
      }
      break;
    case Packet::PacketType::ASKRUN:
      if (OnAskRun(size, buf)) {
        ReadLoop();
      }
      break;
    case Packet::PacketType::DATA:
      if (OnData(size, buf)) {
        ReadLoop();
      }
      break;
    case Packet::PacketType::DISCONNECT:
      OnDisconnect(size, buf);
      break;
    default:
      OnFailure(asio::error::basic_errors::invalid_argument);
      break;
    }
  }

  virtual void OnFailure(const asio::error_code &error) {}
  virtual bool OnConnect(std::size_t size, const void *buf) { return true; }
  virtual bool OnFire(std::size_t size, const void *buf) { return true; }
  virtual bool OnAskRun(std::size_t size, const void *buf) { return true; }
  virtual bool OnData(std::size_t size, const void *buf) { return true; }
  virtual void OnDisconnect(std::size_t size, const void *buf) {}

  template <typename T> void SendPacket(const T &packet) {
    Packet::Header header;
    header.type = T::packet_type;
    header.size = sizeof(packet);

    auto init_size = wbuf_.size();
    auto buf = wbuf_.prepare(sizeof(header) + sizeof(packet));
    std::memcpy(buf.data(), &header, sizeof(header));
    std::memcpy(reinterpret_cast<char *>(buf.data()) + sizeof(header), &packet,
                sizeof(packet));
    wbuf_.commit(buf.size());

    if (!init_size) {
      WriteLoop();
    }
  }

  void SendConnect() { SendPacket(Packet::ConnectRequest()); }
  void SendAskRun() { SendPacket(Packet::AskRunRequest()); }
  void SendFire(const Packet::FireRequest &packet) { SendPacket(packet); }
  void SendDisconnect() { SendPacket(Packet::DisconnectRequest()); }

  virtual pointer_type RefSelf() = 0;
};

template <typename Protocol, typename Inhert>
class SchedulerProxy : public EventLoop<Protocol, Inhert> {
  using eventloop = EventLoop<Protocol, Inhert>;
  using pointer_type = std::shared_ptr<Inhert>;

  struct andop {
    using result_type = bool;

    template <typename InputIterator>
    bool operator()(InputIterator first, InputIterator last) const {
      if (first == last) {
        return bool();
      }
      bool ret = *first++;
      while (first != last) {
        ret = ret && *first;
        ++first;
      }
      return ret;
    }
  };

  boost::signals2::signal<void(const asio::error_code &)> failure_cb_;
  boost::signals2::signal<bool(std::size_t size, const void *buf), andop>
      connect_cb_;
  boost::signals2::signal<bool(std::size_t size, const void *buf), andop>
      fire_cb_;
  boost::signals2::signal<bool(std::size_t size, const void *buf), andop>
      askrun_cb_;
  boost::signals2::signal<void(std::size_t size, const void *buf)>
      disconnect_cb_;

public:
  SchedulerProxy(asio::io_context &ctx, typename Protocol::socket &socket)
      : eventloop(ctx, socket) {
    failure_cb_.connect([](auto) {});
    connect_cb_.connect([](std::size_t size, const void *buf) { return true; });
    fire_cb_.connect([](std::size_t size, const void *buf) { return true; });
    askrun_cb_.connect([](std::size_t size, const void *buf) { return true; });
    disconnect_cb_.connect([](std::size_t size, const void *buf) {});
  }

  void OnFailure(std::function<void(const asio::error_code &error)> func) {
    failure_cb_.connect(std::move(func));
  }
  void OnConnect(std::function<bool(std::size_t, const void *)> func) {
    connect_cb_.connect(std::move(func));
  }
  void OnFire(std::function<bool(std::size_t, const void *)> func) {
    fire_cb_.connect(std::move(func));
  }
  void OnAskRun(std::function<bool(std::size_t, const void *)> func) {
    askrun_cb_.connect(std::move(func));
  }
  void OnDisconnect(std::function<void(std::size_t, const void *)> func) {
    disconnect_cb_.connect(std::move(func));
  }

  void OnFailure(const asio::error_code &error) override { failure_cb_(error); }

  bool OnConnect(std::size_t size, const void *buf) override {
    return connect_cb_(size, buf);
  }

  bool OnFire(std::size_t size, const void *buf) override {
    return fire_cb_(size, buf);
  }

  bool OnAskRun(std::size_t size, const void *buf) override {
    return askrun_cb_(size, buf);
  }

  void OnDisconnect(std::size_t size, const void *buf) override {
    disconnect_cb_(size, buf);
  }
};

} // namespace gsched
