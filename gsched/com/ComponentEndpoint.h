#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>

#include "ChannelBuffer.h"
#include "IOBase.h"

namespace gsched {
namespace com {

template <typename Protocol>
class ComponentEndpoint : public IOBase<Protocol, ComponentEndpoint<Protocol>> {
  using base_type = IOBase<Protocol, ComponentEndpoint<Protocol>>;
  using self_type = ComponentEndpoint<Protocol>;

  struct Header {
    enum Type { NONE, DISCONNECT, CONNECT, DATA, SYNC, COUNT };
    Type type;
    union {
      struct {
        char channel[64];
        std::uint64_t size;
      };
      bool reply;
    };
  };

  std::deque<std::unique_ptr<Header>> hpools_;

  Header rheader_;
  std::deque<std::unique_ptr<Header>> wheader_;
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
    DoRecv(&rheader_, sizeof(rheader_), [this]() {
      switch (rheader_.type) {
      case Header::CONNECT:
        connect_cb_(std::string(rheader_.channel));
        StartRecv();
        break;
      case Header::DISCONNECT:
        disconnect_cb_();
        break;
      case Header::DATA: {
        if (!rheader_.size) {
          commit_cb_(std::string(rheader_.channel), Slice());
          StartRecv();
        } else {
          std::string channel(rheader_.channel);
          Slice slice = prepare_cb_(channel, rheader_.size);
          DoRecv(slice.data(), slice.size(),
                 [this, channel = std::move(channel), slice]() {
                   commit_cb_(channel, slice);
                   StartRecv();
                 });
        }
      } break;
      case Header::SYNC: {
        if (rheader_.reply) {
          sync_cb_(rheader_.reply);
        } else {
          SendSync(true);
        }
        StartRecv();
      } break;
      default:
        DumpMem(GSCHED_FATAL << "unknown type: " << rheader_.type << "\n",
                &rheader_, sizeof(rheader_));
        break;
      }
    });
  }
  void StartSend() {
    GSCHED_CHECK(wheader_.size()) << "broken send buffer";
    const Header *header = wheader_.front().get();
    DoSend(header, sizeof(*header), [this, header]() {
      if (header->type == Header::DATA) {
        Slice slice = slices_.front();
        if (slice.size()) {
          DoSend(slice.data(), slice.size(), [this]() {
            hpools_.emplace_back(std::move(wheader_.front()));
            wheader_.pop_front();
            slices_.pop_front();
            if (wheader_.size()) {
              StartSend();
            }
          });
        } else {
          hpools_.emplace_back(std::move(wheader_.front()));
          wheader_.pop_front();
          slices_.pop_front();
          if (wheader_.size()) {
            StartSend();
          }
        }
      } else {
        hpools_.emplace_back(std::move(wheader_.front()));
        wheader_.pop_front();
        if (wheader_.size()) {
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

  std::unique_ptr<Header> GetHeader() {
    if (hpools_.size()) {
      auto tmp = std::move(hpools_.front());
      hpools_.pop_front();
      return tmp;
    }
    return std::make_unique<Header>();
  }

  void SendRaw(const void *data, std::size_t size) {
    GSCHED_CHECK(!closed_) << "send data on closed channel";
    auto header = GetHeader();
    std::memcpy(header.get(), data, size);
    wheader_.emplace_back(std::move(header));
    if (wheader_.size() == 1) {
      StartSend();
    }
  }

  void SendDisconnect() {
    Header header;
    header.type = Header::DISCONNECT;
    SendRaw(&header, sizeof(header));
  }
  void SendConnect(const std::string &channel) {
    GSCHED_CHECK(channel.size() <= sizeof(Header::channel) - 1)
        << "channel size overflow";
    Header header;
    header.type = Header::CONNECT;
    std::memcpy(header.channel, channel.data(), channel.size());
    header.channel[channel.size()] = '\0';
    SendRaw(&header, sizeof(header));
  }
  void SendData(const std::string &channel, Slice slice) {
    Header header;
    header.type = Header::DATA;
    std::memcpy(header.channel, channel.data(), channel.size());
    header.channel[channel.size()] = '\0';
    header.size = slice.size();

    slices_.emplace_back(std::move(slice));

    SendRaw(&header, sizeof(header));
  }
  void SendSync(bool reply = false) {
    Header header;
    header.type = Header::SYNC;
    header.reply = reply;
    SendRaw(&header, sizeof(header));
  }

  template <typename F> void Sync(F &&cb) {
    OnSync();
    OnSync([this, cb = std::forward<F>(cb)](bool reply) mutable {
      GSCHED_CHECK(reply) << "recv unexcepted unreply sync";
      closed_ = false;
      std::forward<F>(cb)();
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
