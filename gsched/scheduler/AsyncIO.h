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
  template <typename C, typename F1, typename F2>
  void Recv(C &c, F1 &&resolve, F2 &&reject) {
    asio::async_read(
        sock_, asio::buffer(c), asio::transfer_exactly(c.size()),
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

  struct FirePacket {
    enum class FireType { NONE, IDENTITY, ASKRUN, COUNT };
    FireType type;
    union {
      struct {
        std::size_t identity_size;
        char identity[64];
      };
    };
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
  bool OnFire(const Packet *packet) {
    return fire_cb_(packet->data, packet->header.size);
  }
  bool OnRequest(const Packet *packet) {
    return req_cb_(packet->data, packet->header.size);
  }

  void DispatchPacket() {
    auto &&buf = rbuf_.data();
    const Packet *packet = reinterpret_cast<const Packet *>(buf.data());
    CHECK(buf.size() >= sizeof(*packet) + packet->header.size)
        << "broken packet";
    bool flag = false;
    switch (packet->header.type) {
    case Packet::PacketType::DISCONNECT:
      OnDisconnect();
      break;
    case Packet::PacketType::CONNECT:
      flag = OnConnect();
      break;
    case Packet::PacketType::FIRE:
      flag = OnFire(packet);
      break;
    case Packet::PacketType::REQUEST:
      flag = OnRequest(packet);
      break;
    default:
      LOG(FATAL) << "DispatchPacket, unknown packet type: "
                 << static_cast<int>(packet->header.type);
      break;
    }
    rbuf_.consume(sizeof(*packet) + packet->header.size);
    if (flag) {
      RecvLoop();
    }
  }
  void DispatchFailure(const asio::error_code &error) { OnFailure(error); }

  void RecvLoop() {
    auto buf = rbuf_.prepare(sizeof(Packet::Header));
    asyncio_.Recv(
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

  void SendRaw(const void *data, std::size_t size) {
    auto init_size = wbuf_.size();

    auto buf = wbuf_.prepare(size);
    std::memcpy(buf.data(), data, size);
    wbuf_.commit(size);

    if (!init_size) {
      SendLoop();
    }
  }

  void SendDisconnect() {
    Packet packet{{Packet::PacketType::DISCONNECT, 0}};
    SendRaw(&packet, sizeof(packet));
  }
  void SendConnect() {
    Packet packet{{Packet::PacketType::CONNECT, 0}};
    SendRaw(&packet, sizeof(packet));
  }
  void SendFire(const void *data, std::size_t size) {
    Packet packet{{Packet::PacketType::FIRE, size}};
    SendRaw(&packet, sizeof(packet));
    SendRaw(data, size);
  }
  void SendRequest(const void *data, std::size_t size) {
    Packet packet{{Packet::PacketType::REQUEST, size}};
    SendRaw(&packet, sizeof(packet));
    SendRaw(data, size);
  }

  void OnIdentity(std::function<void(std::string)> cb) {
    fire_cb_.connect(
        [this, cb = std::move(cb)](const void *buf, std::size_t size) {
          CHECK(size >= sizeof(FirePacket)) << "recv fire packet, broken ";
          const FirePacket *fire = reinterpret_cast<const FirePacket *>(buf);
          if (fire->type == FirePacket::FireType::IDENTITY) {
            cb(std::string(fire->identity, fire->identity_size));
          }
          return true;
        });
  }

  void OnAskRun(std::function<void()> cb) {
    fire_cb_.connect(
        [this, cb = std::move(cb)](const void *buf, std::size_t size) {
          CHECK(size >= sizeof(FirePacket)) << "recv fire packet, broken ";
          const FirePacket *fire = reinterpret_cast<const FirePacket *>(buf);
          if (fire->type == FirePacket::FireType::ASKRUN) {
            cb();
          }
          return true;
        });
  }

  void SendIdentity(const std::string &identity) {
    CHECK(identity.size() <= sizeof(FirePacket::identity))
        << "identity too long to send";
    FirePacket fire;
    fire.type = FirePacket::FireType::IDENTITY;
    fire.identity_size = identity.size();
    std::memcpy(fire.identity, identity.data(), identity.size());
    SendFire(&fire, sizeof(fire));
  }

  void SendAskRun() {
    FirePacket fire;
    fire.type = FirePacket::FireType::ASKRUN;
    SendFire(&fire, sizeof(fire));
  }
};

} // namespace gsched
