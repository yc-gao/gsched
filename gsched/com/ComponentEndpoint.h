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

  std::function<void(const std::string &)> connect_cb_;
  std::function<void()> disconnect_cb_;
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

  void OnDisconnect(std::function<void()> cb = std::function<void()>()) {
    GSCHED_CHECK(!disconnect_cb_ || !cb) << "overwrite callback";
    disconnect_cb_ = std::move(cb);
  }
  void OnConnect(std::function<void(const std::string &)> cb =
                     std::function<void(const std::string &)>()) {
    GSCHED_CHECK(!connect_cb_ || !cb) << "overwrite callback";
    connect_cb_ = std::move(cb);
  }
  void OnPrepare(std::function<Slice(const std::string &, std::size_t)> cb =
                     std::function<Slice(const std::string &, std::size_t)>()) {
    GSCHED_CHECK(!prepare_cb_ || !cb) << "overwrite callback";
    prepare_cb_ = std::move(cb);
  }
  void OnCommit(std::function<void(const std::string &, Slice)> &&cb =
                    std::function<void(const std::string &, Slice)>()) {
    GSCHED_CHECK(!commit_cb_ || !cb) << "overwrite callback";
    commit_cb_ = std::move(cb);
  }
  void OnSync(std::function<void(bool)> &&cb = std::function<void(bool)>()) {
    GSCHED_CHECK(!sync_cb_ || !cb) << "overwrite callback";
    sync_cb_ = std::move(cb);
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
    auto sync_cb = [](ComponentEndpoint *endpoint, F &&cb) {
      endpoint->closed_ = false;
      cb();
      endpoint->OnSync();
    };
    OnSync([this, cb = std::forward<F>(cb), sync_cb](bool reply) mutable {
      GSCHED_CHECK(reply) << "recv unexcept unreply sync";
      sync_cb(this, std::move(cb));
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
