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
    enum Type { NONE, DISCONNECT, CONNECT, DATA, SYNC };
    Type type;
    union {
      struct {
        char channel[64];
        std::uint64_t size;
      };
      bool reply;
    };
  };

  boost::asio::streambuf rbuf_;
  boost::asio::streambuf wbuf_;
  std::deque<Slice> slices_;

  std::function<void(const std::string &)> connect_cb_{
      [](const std::string &) {}};
  std::function<void()> disconnect_cb_{[]() {}};
  std::function<Slice(const std::string &, std::size_t)> prepare_cb_;
  std::function<void(const std::string &, Slice)> commit_cb_;
  std::function<void(bool)> sync_cb_;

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
      case Header::DATA: {
        if (!header.size) {
          commit_cb_(std::string(header.channel), Slice());
          StartRecv();
        } else {
          std::string channel(header.channel);
          Slice slice = prepare_cb_(channel, header.size);
          DoRecv(slice.data(), slice.size(),
                 [this, channel = std::move(channel), slice]() {
                   commit_cb_(channel, slice);
                   StartRecv();
                 });
        }
      } break;
      case Header::SYNC: {
        sync_cb_(header.reply);
        StartRecv();
      } break;
      default:
        GSCHED_CHECK(false) << "unknown type: " << header.type;
        break;
      }
    });
  }
  void StartSend() {
    GSCHED_CHECK(wbuf_.size() >= sizeof(Header)) << "broken send buffer";
    auto buf = wbuf_.data();
    DoSend(buf.data(), sizeof(Header),
           [this, header = *reinterpret_cast<const Header *>(buf.data())]() {
             if (header.type == Header::DATA) {
               Slice slice = slices_.front();
               if (slice.size()) {
                 DoSend(slice.data(), slice.size(), [this]() {
                   wbuf_.consume(sizeof(Header));
                   slices_.pop_front();
                   if (wbuf_.size()) {
                     StartSend();
                   }
                 });
               } else {
                 wbuf_.consume(sizeof(Header));
                 slices_.pop_front();
                 if (wbuf_.size()) {
                   StartSend();
                 }
               }
             } else {
               wbuf_.consume(sizeof(Header));
               if (wbuf_.size()) {
                 StartSend();
               }
             }
           });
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
  void OnPrepare() { prepare_cb_ = decltype(prepare_cb_)(); }
  template <typename F> void OnPrepare(F &&cb) {
    prepare_cb_ = std::forward<F>(cb);
  }
  void OnCommit() { commit_cb_ = decltype(commit_cb_)(); }
  template <typename F> void OnCommit(F &&cb) {
    commit_cb_ = std::forward<F>(cb);
  }
  void OnSync() { sync_cb_ = decltype(sync_cb_)(); }
  template <typename F> void OnSync(F &&cb) { sync_cb_ = std::forward<F>(cb); }

  void SendRaw(const void *data, std::size_t size) {
    GSCHED_CHECK(!closed_) << "send data on closed channel";
    auto buf = wbuf_.prepare(size);
    std::memcpy(buf.data(), data, size);
    wbuf_.commit(size);
    if (wbuf_.size() == size) {
      StartSend();
    }
  }

  void SendDisconnect() {
    Header header{Header::DISCONNECT};
    SendRaw(&header, sizeof(header));
  }
  void SendConnect(const std::string &channel) {
    GSCHED_CHECK(channel.size() <= sizeof(Header::channel) - 1)
        << "channel size overflow";
    Header header{Header::CONNECT};
    std::memcpy(header.channel, channel.data(), channel.size());
    header.channel[channel.size()] = '\0';
    SendRaw(&header, sizeof(header));
  }
  void SendData(const std::string &channel, Slice slice) {
    slices_.emplace_back(slice);

    Header header{Header::DATA};
    std::memcpy(header.channel, channel.data(), channel.size());
    header.channel[channel.size()] = '\0';
    header.size = slice.size();

    SendRaw(&header, sizeof(header));
  }
  void SendSync(bool reply = false) {
    Header header{Header::SYNC};
    header.reply = reply;
    SendRaw(&header, sizeof(header));
  }

  template <typename F> void Sync(F &&cb) {
    OnSync([this, cb = std::forward<F>(cb)](bool reply) {
      GSCHED_CHECK(reply) << "recv unexcept unreply sync";
      closed_ = false;
      OnSync();
      cb();
    });
    SendSync();
    closed_ = true;
  }
  void Close() {
    SendDisconnect();
    closed_ = true;
  }
};

} // namespace com
} // namespace gsched
