#pragma once
#include <functional>
#include <iostream>
#include <memory>
#include <vector>

#include <asio.hpp>
#include <boost/signals2.hpp>

#include "common.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol> class AsyncIO {
  using self_type = AsyncIO<Protocol>;

  typename Protocol::socket &sock_;

public:
  AsyncIO(typename Protocol::socket &sock) : sock_(sock) {}

  template <typename F1, typename F2>
  void Recv(void *data, std::size_t size, F1 &&resolve, F2 &&reject) {
    asio::async_read(
        sock_, asio::buffer(data, size), asio::transfer_exactly(size),
        [resolve = std::forward<F1>(resolve),
         reject = std::forward<F2>(reject)](const asio::error_code &error,
                                            std::size_t bytes_transferred) {
          if (error) {
            reject(error);
          } else {
            resolve();
          }
        });
  }
  template <typename F1, typename F2>
  void Send(const void *data, std::size_t size, F1 &&resolve, F2 &&reject) {
    asio::async_write(
        sock_, asio::buffer(data, size), asio::transfer_exactly(size),
        [resolve = std::forward<F1>(resolve),
         reject = std::forward<F2>(reject)](const asio::error_code &error,
                                            std::size_t bytes_transferred) {
          if (error) {
            reject(error);
          } else {
            resolve();
          }
        });
  }

  template <typename F1, typename F2>
  void RecvHeader(void *data, std::size_t size, F1 &&resolve, F2 &&reject) {
    CHECK(size >= sizeof(Packet::Header)) << "buffer too small to store header";
    Recv(data, sizeof(Packet::Header), std::forward<F1>(resolve),
         std::forward<F2>(reject));
  }
};

template <typename Protocol, typename Inhert> class SchedulerProxy {
  using self_type = SchedulerProxy<Protocol, Inhert>;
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

  AsyncIO<Protocol> asyncio_;
  asio::streambuf rbuf_;
  asio::streambuf wbuf_;

  boost::signals2::signal<void(const asio::error_code &)> failure_cb_;
  boost::signals2::signal<void()> disconnect_cb_;
  boost::signals2::signal<bool(), andop> connect_cb_;
  boost::signals2::signal<bool(const void *buf, std::size_t size), andop>
      fire_cb_;
  boost::signals2::signal<bool(const void *buf, std::size_t size), andop>
      req_cb_;

  asio::error_code last_error_;

protected:
  void OnFailure(const asio::error_code &error) { failure_cb_(error); }
  void OnDisconnect() { disconnect_cb_(); }
  bool OnConnect() { return connect_cb_(); }
  bool OnFire() {
    auto buf = rbuf_.data();
    const Packet::Header *header =
        reinterpret_cast<const Packet::Header *>(buf.data());
    return fire_cb_((char *)header + sizeof(Packet::Header), header->size);
  }
  bool OnRequest() {
    auto buf = rbuf_.data();
    const Packet::Header *header =
        reinterpret_cast<const Packet::Header *>(buf.data());
    return req_cb_((char *)header + sizeof(Packet::Header), header->size);
  }

  void DispatchPacket() {
    auto buf = rbuf_.data();
    const Packet::Header *header =
        reinterpret_cast<const Packet::Header *>(buf.data());
    bool flag = false;
    switch (header->type) {
    case Packet::PacketType::DISCONNECT:
      OnDisconnect();
      break;
    case Packet::PacketType::CONNECT:
      flag = OnConnect();
      break;
    case Packet::PacketType::FIRE:
      flag = OnFire();
      break;
    case Packet::PacketType::REQUEST:
      flag = OnRequest();
      break;
    default:
      LOG(ERROR) << "DispatchPacket, unknown packet type: "
                 << static_cast<int>(header->type);
      DispatchFailure(asio::error::broken_pipe);
      break;
    }
    rbuf_.consume(sizeof(*header) + header->size);
    if (flag) {
      RecvLoop();
    }
  }
  void DispatchFailure(const asio::error_code &error) { OnFailure(error); }

  void RecvLoop() {
    auto buf = rbuf_.prepare(sizeof(Packet::Header));
    asyncio_.RecvHeader(
        buf.data(), buf.size(),
        [this, buf, self = RefSelf()]() {
          rbuf_.commit(buf.size());
          const Packet::Header *header =
              reinterpret_cast<const Packet::Header *>(rbuf_.data().data());

          auto buf = rbuf_.prepare(header->size);
          asyncio_.Recv(
              buf.data(), buf.size(),
              [this, buf, self = RefSelf()]() {
                rbuf_.commit(buf.size());
                DispatchPacket();
              },
              [this, self = RefSelf()](const asio::error_code &error) {
                DispatchFailure(error);
              });
        },
        [this, self = RefSelf()](const asio::error_code &error) {
          DispatchFailure(error);
        });
  }
  void SendLoop() {
    if (wbuf_.size()) {
      auto buf = wbuf_.data();
      asyncio_.Send(
          buf.data(), buf.size(),
          [this, buf, self = RefSelf()]() {
            wbuf_.consume(buf.size());
            if (wbuf_.size()) {
              SendLoop();
            }
          },
          [this, self = RefSelf()](const asio::error_code &error) {
            DispatchFailure(error);
          });
    }
  }

public:
  SchedulerProxy(typename Protocol::socket &sock) : asyncio_(sock) {
    failure_cb_.connect(
        [this](const asio::error_code &error) { last_error_ = error; });
  }

  asio::error_code LastError() const { return last_error_; }
  virtual pointer_type RefSelf() = 0;

  void OnFailure(std::function<void()> cb) {
    failure_cb_.connect(
        [this, cb = std::move(cb)](const asio::error_code &error) { cb(); });
  }
  void OnDisconnect(std::function<void()> cb) {
    disconnect_cb_.connect([this, cb = std::move(cb)]() { cb(); });
  }

  void OnConnect(std::function<void()> cb) {
    connect_cb_.connect([this, cb = std::move(cb)]() {
      cb();
      return true;
    });
  }

  void OnIdentity(std::function<void(std::string)> cb) {
    fire_cb_.connect([this, cb = std::move(cb)](const void *buf,
                                                std::size_t size) {
      CHECK(size >= sizeof(Packet::FirePacket)) << "recv fire packet, broken";
      const Packet::FirePacket *packet =
          reinterpret_cast<const Packet::FirePacket *>(buf);
      if (packet->type == Packet::FireType::IDENTITY) {
        cb(std::string(packet->identity, packet->identity_size));
      }
      return true;
    });
  }

  void OnAskRun(std::function<void()> cb) {
    req_cb_.connect([this, cb = std::move(cb)](const void *buf,
                                               std::size_t size) {
      CHECK(size >= sizeof(Packet::ReqPacket)) << "recv request packet, broken";
      const Packet::ReqPacket *packet =
          reinterpret_cast<const Packet::ReqPacket *>(buf);
      if (packet->type == Packet::ReqType::ASKRUN) {
        cb();
      }
      return true;
    });
  }

  template <typename P> void SendPacket(P &&packet) {
    auto init_size = wbuf_.size();
    auto buf = wbuf_.prepare(sizeof(Packet::Header) + sizeof(packet));

    Packet::Header *header = reinterpret_cast<Packet::Header *>(buf.data());
    header->type = packet.packet_type;
    header->size = sizeof(packet);

    std::memcpy((char *)buf.data() + sizeof(Packet::Header), &packet,
                sizeof(packet));

    wbuf_.commit(buf.size());
    if (!init_size) {
      SendLoop();
    }
  }

  void SendDisconnect() { SendPacket(Packet::DisconnectPacket()); }
  void SendConnect() { SendPacket(Packet::ConnectPacket()); }
  void SendFire(const Packet::FirePacket &packet) { SendPacket(packet); }
  void SendRequest(const Packet::ReqPacket &packet) { SendPacket(packet); }

  void SendAskRun() {
    this->SendRequest(Packet::ReqPacket{Packet::ReqType::ASKRUN});
  }
};

} // namespace gsched
