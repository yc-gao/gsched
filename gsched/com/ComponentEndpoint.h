#pragma once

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
    enum Type { NONE, CONNECT, DISCONNECT, DATA };
    Type type;
    union {
      char data[128];
      struct {
        char channel[64];
        std::uint64_t size;
      };
    };
  };

  boost::asio::streambuf rbuf_;
  boost::asio::streambuf wbuf_;
  std::deque<Slice> slices_;

  std::function<void(std::string)> connect_cb_;
  std::function<void()> disconnect_cb_;
  std::function<Slice(std::string, std::size_t)> prepare_cb_;
  std::function<void(std::string, Slice)> commit_cb_;

  bool closed_{false};

public:
  using base_type::base_type;

  using base_type::DoRecv;
  void StartRecv() {
    GSCHED_CHECK(!rbuf_.size()) << "broken recv buffer";
    auto buf = rbuf_.prepare(sizeof(Header));
    DoRecv(buf.data(), buf.size(), [this, buf]() {
      rbuf_.commit(buf.size());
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
        Slice slice = prepare_cb_(std::string(header.channel), header.size);
        DoRecv(slice.data(), slice.size(),
               [this, channel = std::string(header.channel), slice]() {
                 commit_cb_(channel, slice);
                 StartRecv();
               });
      } break;
      default:
        GSCHED_CHECK(false) << "unknown packet type " << header.type;
        break;
      }
    });
  }
  void OnConnect() { connect_cb_ = decltype(connect_cb_)(); }
  void OnDisconnect() { disconnect_cb_ = decltype(disconnect_cb_)(); }
  void OnPrepare() { prepare_cb_ = decltype(prepare_cb_)(); }
  void OnCommit() { commit_cb_ = decltype(commit_cb_)(); }

  template <typename F> void OnConnect(F &&cb) {
    connect_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnDisconnect(F &&cb) {
    disconnect_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnPrepare(F &&cb) {
    prepare_cb_ = std::forward<F>(cb);
  }
  template <typename F> void OnCommit(F &&cb) {
    commit_cb_ = std::forward<F>(cb);
  }

  using base_type::DoSend;
  void StartSend() {
    GSCHED_CHECK(wbuf_.size() >= sizeof(Header)) << "broken send buffer";
    auto buf = wbuf_.data();
    DoSend(buf.data(), sizeof(Header), [this, buf]() {
      const Header *header = reinterpret_cast<const Header *>(buf.data());
      if (header->type == Header::DATA) {
        Slice slice = slices_.front();
        if (header->size) {
          DoSend(slice.data(), slice.size(), [this, slice]() {
            slices_.pop_front();
            wbuf_.consume(sizeof(Header));
            if (wbuf_.size()) {
              StartSend();
            }
          });
        } else {
          slices_.pop_front();
          wbuf_.consume(sizeof(Header));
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

  void SendRaw(const void *data, std::size_t size) {
    GSCHED_CHECK(!closed_) << "send data on closed socket";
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
  void SendData(const std::string &channel, Slice slice) {
    GSCHED_CHECK(channel.size() <= sizeof(Header::channel) - 1)
        << "channel size overflow";
    Header header{Header::DATA};
    std::memcpy(header.channel, channel.data(), channel.size());
    header.channel[channel.size()] = '\0';
    header.size = slice.size();
    SendRaw(&header, sizeof(header));

    slices_.emplace_back(std::move(slice));
  }

  void Connect(const std::string &channel) { SendConnect(channel); }
  void Close() {
    SendDisconnect();
    closed_ = true;
  }
};

} // namespace com
} // namespace gsched
