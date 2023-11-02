#pragma once
#include <vector>

#include <asio.hpp>

#include "common.h"

namespace gsched {

template <typename Protocol> class EventLoop {
  asio::io_context &ctx_;
  typename Protocol::socket socket_;
  std::vector<char> buf_;

protected:
  template <typename S, typename C, typename F1, typename F2>
  void SendPacket(S &socket, const C &c, F1 &&resolve, F2 &&reject) {
    asio::async_write(
        socket, asio::buffer(c), asio::transfer_exactly(c.size()),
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
  void RecvPacket(S &socket, C &c, F1 &&resolve, F2 &&reject) {
    c.resize(sizeof(Packet::Header));
    asio::async_read(
        socket, asio::buffer(c), asio::transfer_exactly(c.size()),
        [&socket, &c, resolve = std::forward<F1>(resolve),
         reject = std::forward<F2>(reject)](const asio::error_code &error,
                                            std::size_t bytes_transferred) {
          if (error || bytes_transferred != c.size()) {
            reject();
          } else {
            Packet::Header header =
                *reinterpret_cast<Packet::Header *>(c.data());
            c.resize(header.size);

            asio::async_read(
                socket, asio::buffer(c), asio::transfer_exactly(c.size()),
                [header, &socket, &c, resolve = std::move(resolve),
                 reject = std::move(reject)](const asio::error_code &error,
                                             std::size_t bytes_transferred) {
                  if (error || bytes_transferred != c.size()) {
                    reject();
                  } else {
                    resolve(header.type, c);
                  }
                });
          }
        });
  }

public:
  EventLoop(asio::io_context &ctx, typename Protocol::socket socket)
      : ctx_(ctx), socket_(std::move(socket)) {}

  void MainLoop() {
    RecvPacket(
        socket_, buf_,
        [self = RefSelf()](const Packet::PacketType &type,
                           const std::vector<char> &buf) {
          self->DispatchPacket(type, buf);
        },
        [self = RefSelf()]() { self->OnFailure(); });
  }

  void DispatchPacket(const Packet::PacketType &type,
                      const std::vector<char> &buf) {
    switch (type) {
    case Packet::PacketType::FIRE:
      OnFire(buf.size(), buf.data());
      break;
    case Packet::PacketType::CONNECT:
      OnConnect(buf.size(), buf.data());
      break;
    case Packet::PacketType::ASKRUN:
      OnAskRun(buf.size(), buf.data());
      break;
    case Packet::PacketType::DISCONNECT:
      OnDisconnect(buf.size(), buf.data());
      break;
    default:
      OnFailure();
      break;
    }
  }

  virtual std::shared_ptr<EventLoop> RefSelf() = 0;

  virtual void OnFailure() {}
  virtual void OnFire(std::size_t size, const void *buf) { MainLoop(); }
  virtual void OnConnect(std::size_t size, const void *buf) { MainLoop(); }
  virtual void OnAskRun(std::size_t size, const void *buf) { MainLoop(); }
  virtual void OnDisconnect(std::size_t size, const void *buf) {}

  template <typename C, typename F1, typename F2>
  void SendConnect(C &c, F1 &&resolve, F2 &&reject) {
    Packet::make_connect(c);
    SendPacket(
        socket_, c,
        [self = RefSelf(), resolve = std::forward<F1>(resolve)]() {
          resolve();
        },
        [self = RefSelf(), reject = std::forward<F2>(reject)]() { reject(); });
  }
  template <typename C, typename F1, typename F2>
  void SendAskRun(C &c, F1 &&resolve, F2 &&reject) {
    Packet::make_askrun(c);
    SendPacket(
        socket_, c,
        [self = RefSelf(), resolve = std::forward<F1>(resolve)]() {
          resolve();
        },
        [self = RefSelf(), reject = std::forward<F2>(reject)]() { reject(); });
  }

  template <typename F1, typename F2>
  void SendAskRun(F1 &&resolve, F2 &&reject) {
    std::size_t size = sizeof(Packet::Header) + sizeof(Packet::AskRunRequest);
    std::shared_ptr<char[]> buf(new char[size]);
    Packet::make_askrun(size, buf.get());
    SendPacket(
        socket_, asio::buffer(buf.get(), size),
        [buf, resolve = std::forward<F1>(resolve)]() { resolve(); },
        [buf, reject = std::forward<F2>(reject)]() { reject(); });
  }

  template <typename F1, typename F2>
  void SendDisconnect(F1 &&resolve, F2 &&reject) {
    std::size_t size =
        sizeof(Packet::Header) + sizeof(Packet::DisconnectRequest);
    std::shared_ptr<char[]> buf(new char[size]);
    Packet::make_disconnect(size, buf.get());
    SendPacket(
        socket_, asio::buffer(buf.get(), size),
        [buf, resolve = std::forward<F1>(resolve)]() { resolve(); },
        [buf, reject = std::forward<F2>(reject)]() { reject(); });
  }

  typename Protocol::socket &Socket() { return socket_; }
  auto &Buffer() { return buf_; }
};

} // namespace gsched
