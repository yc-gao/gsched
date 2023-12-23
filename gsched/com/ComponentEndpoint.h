#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>

#include "boost/asio/streambuf.hpp"

#include "ChannelBuffer.h"
#include "IOBase.h"

namespace gsched {
namespace com {

template <typename Protocol>
class ComponentEndpoint : public IOBase<Protocol, ComponentEndpoint<Protocol>> {
  using base_type = IOBase<Protocol, ComponentEndpoint<Protocol>>;
  using self_type = ComponentEndpoint<Protocol>;

  struct Header {
    enum Type { NONE, DISCONNECT, CONNECT, DATA };
    Type type;
    union {
      char channel[64];
    };
  };

  boost::asio::streambuf rbuf_;
  boost::asio::streambuf wbuf_;

  std::function<void(const std::string &)> connect_cb_{
      [](const std::string &) {}};
  std::function<void()> disconnect_cb_{[]() {}};

  bool closed_{false};

  using base_type::base_type;

public:
  using base_type::DoRecv;
  using base_type::DoSend;

  void StartRecv() {
    GSCHED_CHECK(!rbuf_.size()) << "broken recv buffer";
    auto buf = rbuf_.prepare(sizeof(Header));
    DoRecv(buf.data(), buf.size(), [this]() {
      rbuf_.commit(sizeof(Header));
      Header header = *reinterpret_cast<const Header *>(rbuf_.data().data());
      rbuf_.consume(sizeof(Header));

      switch (header.type) {
      case Header::CONNECT:
        connect_cb_(std::string(header.channel));
        StartRecv();
        break;
      case Header::DISCONNECT:
        disconnect_cb_();
        break;
      default:
        break;
      }
    });
  }
  void StartSend() {
    GSCHED_CHECK(wbuf_.size() >= sizeof(Header)) << "broken send buffer";
    auto buf = wbuf_.data();
    DoSend(buf.data(), buf.size(), [this]() {
      wbuf_.consume(sizeof(Header));
      if (wbuf_.size()) {
        StartSend();
      }
    });
  }

  void OnConnect() {
    connect_cb_ = [](const std::string &) {};
  }
  template <typename F> void OnConnect(F &&cb) {
    connect_cb_ = [prev = std::move(connect_cb_),
                   cb = std::forward<F>(cb)](const std::string &channel) {
      prev(channel);
      cb(channel);
    };
  }
  void OnDisconnect() {
    disconnect_cb_ = []() {};
  }
  template <typename F> void OnDisconnect(F &&cb) {
    disconnect_cb_ = [prev = std::move(disconnect_cb_),
                      cb = std::forward<F>(cb)]() {
      prev();
      cb();
    };
  }

  void SendRaw(const void *data, std::size_t size) {
    GSCHED_CHECK(!closed_) << "send data on closed channel";
    auto buf = wbuf_.prepare(size);
    std::memcpy(buf.data(), data, size);
    wbuf_.commit(size);
    if (wbuf_.size() == size) {
      StartSend();
    }
  }

  void SendConnect(const std::string &channel) {
    GSCHED_CHECK(channel.size() <= sizeof(Header::channel) - 1)
        << "channel size overflow";
    Header header{Header::CONNECT};
    std::memcpy(header.channel, channel.data(), channel.size());
    header.channel[channel.size()] = '\0';
    SendRaw(&header, sizeof(header));
  }

  void SendDisconnect() {
    Header header{Header::DISCONNECT};
    SendRaw(&header, sizeof(header));
  }

  void Close() {
    SendDisconnect();
    closed_ = true;
  }
};

} // namespace com
} // namespace gsched
