#pragma once
#include <iostream>
#include <memory>
#include <vector>

#include <asio.hpp>
#include <boost/signals2.hpp>

#include "common.h"

namespace gsched {

template <typename Protocol, typename Inhert> class EventLoop {
  using pointer_type = std::shared_ptr<Inhert>;

  asio::io_context &ctx_;
  typename Protocol::socket &socket_;

  asio::streambuf rbuf_;
  asio::streambuf wbuf_;

protected:
  EventLoop(asio::io_context &ctx, typename Protocol::socket &socket)
      : ctx_(ctx), socket_(socket) {}

  void ReadBody(const Packet::Header &header) {
    if (rbuf_.size() >= header.size) {
      bool flag = DispatchPacket(header.type, header.size, rbuf_.data().data());
      rbuf_.consume(header.size);
      if (flag) {
        ReadLoop();
      }
    } else {
      asio::async_read(
          socket_, rbuf_.prepare(1024),
          asio::transfer_at_least(header.size - rbuf_.size()),
          [this, header, self = RefSelf()](const asio::error_code &error,
                                           std::size_t bytes_transferred) {
            if (error) {
              OnFailure(error);
            } else {
              rbuf_.commit(bytes_transferred);
              ReadBody(header);
            }
          });
    }
  }
  void ReadLoop() {
    if (rbuf_.size() >= sizeof(Packet::Header)) {
      Packet::Header header =
          *reinterpret_cast<const Packet::Header *>(rbuf_.data().data());
      rbuf_.consume(sizeof(Packet::Header));
      ReadBody(header);
    } else {
      asio::async_read(
          socket_, rbuf_.prepare(1024),
          asio::transfer_at_least(sizeof(Packet::Header) - rbuf_.size()),
          [this, self = RefSelf()](const asio::error_code &error,
                                   std::size_t bytes_transferred) {
            if (error) {
              OnFailure(error);
            } else {
              rbuf_.commit(bytes_transferred);
              ReadLoop();
            }
          });
    }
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

  virtual void OnFailure(const asio::error_code &error) = 0;
  virtual bool OnConnect(std::size_t size, const void *buf) = 0;
  virtual bool OnFire(std::size_t size, const void *buf) = 0;
  virtual bool OnAskRun(std::size_t size, const void *buf) = 0;
  virtual bool OnData(std::size_t size, const void *buf) = 0;
  virtual void OnDisconnect(std::size_t size, const void *buf) = 0;

  bool DispatchPacket(Packet::PacketType type, std::size_t size,
                      const void *buf) {
    switch (type) {
    case Packet::PacketType::CONNECT:
      return OnConnect(size, buf);
      break;
    case Packet::PacketType::FIRE:
      return OnFire(size, buf);
      break;
    case Packet::PacketType::ASKRUN:
      return OnAskRun(size, buf);
      break;
    case Packet::PacketType::DATA:
      return OnData(size, buf);
      break;
    case Packet::PacketType::DISCONNECT:
      OnDisconnect(size, buf);
      return false;
      break;
    default:
      OnFailure(asio::error::basic_errors::invalid_argument);
      return false;
      break;
    }
  }

public:
  void SendRawData(const void *ptr, std::size_t size) {
    auto init_size = wbuf_.size();
    auto buf = wbuf_.prepare(size);
    std::memcpy(buf.data(), ptr, size);
    wbuf_.commit(buf.size());
    if (!init_size) {
      WriteLoop();
    }
  }
  template <typename T>
  void SendPacket(const T &packet, std::size_t size = sizeof(T)) {
    Packet::Header header;
    header.type = T::packet_type;
    header.size = size;
    SendRawData(&header, sizeof(header));
    SendRawData(&packet, size);
  }

  void SendConnect() { SendPacket(Packet::ConnectRequest()); }
  void SendAskRun() { SendPacket(Packet::AskRunRequest()); }
  void SendFire(const Packet::FireRequest &packet) { SendPacket(packet); }
  void SendData(const void *ptr, std::size_t size) {
    SendPacket(*reinterpret_cast<const Packet::DataRequest *>(ptr), size);
  }
  void SendDisconnect() { SendPacket(Packet::DisconnectRequest()); }

  virtual pointer_type RefSelf() = 0;
};

template <typename Protocol, typename Inhert>
class ProxyBase : public EventLoop<Protocol, Inhert> {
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
  boost::signals2::signal<bool(std::size_t size, const void *buf), andop>
      data_cb_;
  boost::signals2::signal<void(std::size_t size, const void *buf)>
      disconnect_cb_;

  asio::error_code last_error_;

protected:
  ProxyBase(asio::io_context &ctx, typename Protocol::socket &socket)
      : EventLoop<Protocol, Inhert>(ctx, socket) {
    failure_cb_.connect(
        [this](const asio::error_code &ec) { last_error_ = ec; });
    connect_cb_.connect([](std::size_t size, const void *buf) { return true; });
    fire_cb_.connect([](std::size_t size, const void *buf) { return true; });
    askrun_cb_.connect([](std::size_t size, const void *buf) { return true; });
    data_cb_.connect([](std::size_t size, const void *buf) { return true; });
    disconnect_cb_.connect([](std::size_t size, const void *buf) {});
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

  bool OnData(std::size_t size, const void *buf) override {
    return data_cb_(size, buf);
  }

  void OnDisconnect(std::size_t size, const void *buf) override {
    disconnect_cb_(size, buf);
  }

public:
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
  void OnData(std::function<bool(std::size_t, const void *)> func) {
    data_cb_.connect(std::move(func));
  }
  void OnDisconnect(std::function<void(std::size_t, const void *)> func) {
    disconnect_cb_.connect(std::move(func));
  }

  asio::error_code LastError() const { return last_error_; }
};

} // namespace gsched
