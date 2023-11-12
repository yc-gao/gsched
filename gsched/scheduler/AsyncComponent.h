#pragma once
#include <chrono>
#include <functional>
#include <gsl/span>
#include <memory>
#include <utility>
#include <vector>

#include <asio.hpp>

#include "AsyncIO.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class ChannelBuffer {
  std::vector<char> fg_;
  std::vector<char> bg_;

  std::size_t bg_counter_{0};

public:
  void Flip() { std::swap(fg_, bg_); }

  void clear() { fg_.clear(); }

  gsl::span<char> front(std::size_t size = 0) {
    if (size) {
      fg_.resize(size);
    }
    return fg_;
  }
  gsl::span<char> back(std::size_t size = 0) {
    if (size) {
      bg_.resize(size);
    }
    return bg_;
  }

  gsl::span<char> back_ref(std::size_t size = 0) {
    ++bg_counter_;
    return back(size);
  }
  bool back_unref() {
    if (!--bg_counter_) {
      Flip();
      return true;
    }
    return false;
  }
};

class ChannelStorage {
  std::unordered_map<std::string, ChannelBuffer> channel2buffer_;

public:
  auto clear(const std::string &channel) {
    return channel2buffer_[channel].clear();
  }
  auto front(const std::string &channel, std::size_t size = 0) {
    return channel2buffer_[channel].front(size);
  }
  auto back_ref(const std::string &channel, std::size_t size = 0) {
    return channel2buffer_[channel].back_ref(size);
  }
  auto back_unref(const std::string &channel) {
    return channel2buffer_[channel].back_unref();
  }
};

template <typename Protocol>
class EndpointProxy
    : public std::enable_shared_from_this<EndpointProxy<Protocol>> {
  using self_type = EndpointProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  struct ChannelPacket {
    std::size_t channel_size;
    char channel[128];
    std::size_t size;
  };

  asio::io_context &ctx_;
  typename Protocol::socket sock_;
  AsyncIO<Protocol> asyncio_;

  ChannelStorage &storage_;

  ChannelPacket packet;

  EndpointProxy(asio::io_context &ctx, typename Protocol::socket sock,
                ChannelStorage &storage)
      : ctx_(ctx), sock_(std::move(sock)), asyncio_(sock_), storage_(storage) {}
  EndpointProxy(asio::io_context &ctx, ChannelStorage &storage)
      : ctx_(ctx), sock_(ctx_), asyncio_(sock_), storage_(storage) {}

public:
  void StartRead() {
    asyncio_.Recv(
        &packet, sizeof(packet),
        [this, self = this->shared_from_this()]() {
          // 1. parse channel
          std::string channel(packet.channel, packet.channel_size);
          // 2. prepare packet buffer
          auto &&buf = storage_.back_ref(channel, packet.size);

          // 3. read data
          asyncio_.Recv(
              buf.data(), buf.size(),
              [this, channel = std::move(channel),
               self = this->shared_from_this()]() {
                // 4. commit packet and start next loop
                storage_.back_unref(channel);
              },
              [this,
               self = this->shared_from_this()](const asio::error_code &error) {
                LOG(ERROR) << "recv packet failed, msg: " << error.message();
              });
        },
        [this, self = this->shared_from_this()](const asio::error_code &error) {
          LOG(ERROR) << "recv packet failed, msg: " << error.message();
        });
  }

  void StartConnect(typename Protocol::endpoint endpoint) {
    sock_.async_connect(endpoint, [endpoint](const asio::error_code &error) {
      if (error) {
        LOG(ERROR) << "connect " << endpoint.path()
                   << " failed, msg: " << error.message();
      }
    });
  }

  void SendChannel(const std::string &channel, gsl::span<char> buf) {
    packet.channel_size = channel.size();
    std::memcpy(packet.channel, channel.data(), channel.size());
    packet.size = buf.size();
    asyncio_.Send(
        &packet, sizeof(packet),
        [this, channel, buf, self = this->shared_from_this()]() {
          asyncio_.Send(
              buf.data(), buf.size(),
              [this, channel, self = this->shared_from_this()]() {
                storage_.back_unref(channel);
              },
              [this,
               self = this->shared_from_this()](const asio::error_code &error) {
                LOG(ERROR) << "send packet body failed, msg: "
                           << error.message();
              });
        },
        [this, self = this->shared_from_this()](const asio::error_code &error) {
          LOG(ERROR) << "send packet header failed, msg: " << error.message();
        });
  }

  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

class ComPlugin {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = EndpointProxy<Protocol>;

  Component *comp_;
  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  std::unordered_map<std::string, ConnectionConfig> connections_;
  ChannelStorage &storage_;

  std::unordered_map<std::string, std::shared_ptr<proxy_type>> endpoint2proxy_;

public:
  ComPlugin(Component *comp, asio::io_context &ctx,
            std::unordered_map<std::string, ConnectionConfig> connections,
            ChannelStorage &storage)
      : comp_(comp), ctx_(ctx),
        acceptor_(ctx_, GSOCK_PREFIX "/" + comp_->Identity() + ".sock"),
        timer_(ctx_), connections_(std::move(connections)), storage_(storage) {}

  void Start() {
    acceptor_.async_accept(
        [this](const asio::error_code &error, Protocol::socket sock) {
          if (error == asio::error::operation_aborted) {
            return;
          }
          if (error) {
            LOG(ERROR) << "accept error, msg: " << error.message();
          } else {
            proxy_type::Create(ctx_, std::move(sock), storage_)->StartRead();
          }
        });

    timer_.expires_after(std::chrono::seconds(1));
    timer_.async_wait([this](const asio::error_code &error) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (error) {
        LOG(ERROR) << "accept error, msg: " << error.message();
      } else {
        for (auto &&item : connections_) {
          auto &&channel = item.first;
          auto &&conn = item.second;
          if (conn.src == comp_->Identity()) {
            for (auto &&dst : conn.dst) {
              if (!endpoint2proxy_.count(dst)) {
                auto proxy = proxy_type::Create(ctx_, storage_);
                proxy->StartConnect(GSOCK_PREFIX "/" + dst + ".sock");
                endpoint2proxy_[dst] = std::move(proxy);
              }
            }
          }
        }
      }
    });
  }

  void SendChannel(const std::string &channel) {
    storage_.back_ref(channel);
    if (storage_.back_unref(channel)) {
      auto &&conn = connections_[channel];
      if (conn.src != comp_->Identity()) {
        LOG(ERROR) << "send failed, " << comp_->Identity()
                   << " not the src for channel " << channel;
        return;
      }
      for (auto &&dst : conn.dst) {
        auto iter = endpoint2proxy_.find(dst);
        if (iter == endpoint2proxy_.end()) {
          LOG(ERROR) << "send failed, dst " << dst << " not connected";
          continue;
        }
        iter->second->SendChannel(channel, storage_.back_ref(channel));
      }
    } else {
      LOG(ERROR) << "drop packet in channel: " << channel;
    }
  }
  void Shutdown() {
    endpoint2proxy_.clear();
    timer_.cancel();
    acceptor_.cancel();
  }
};

class AsyncComponent : public Component {
  ChannelStorage storage_;

  std::unique_ptr<ComPlugin> com_;

public:
  using Component::Component;

  auto GetBuffer(const std::string &channel, std::size_t size = 0) {
    return storage_.front(channel, size);
  }
  void Commit(const std::string &channel) { com_->SendChannel(channel); }
  void Consume(const std::string &channel) { storage_.clear(channel); }

  void AsyncComInit(void *ctx, const std::string &connections) override {
    com_ = std::make_unique<ComPlugin>(
        this, *reinterpret_cast<asio::io_context *>(ctx),
        CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
            connections),
        storage_);
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }
};

} // namespace gsched
