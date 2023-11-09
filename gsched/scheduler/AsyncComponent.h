#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <system_error>

#include <asio.hpp>
#include <utility>

#include "AsyncIO.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class ChannelStorage {
  using buffer_type = std::vector<char>;

  std::unordered_map<std::string, buffer_type> channel2buffer_;
  std::unordered_map<std::string, bool> channel_locked_;

public:
  class ChannelEntry {
    ChannelStorage *storage_;
    std::string channel_;

    void *buf_;
    std::size_t size_;

  public:
    ~ChannelEntry() { storage_->UnlockChannel(channel_); }
    ChannelEntry(const ChannelEntry &) = delete;
    ChannelEntry &operator=(const ChannelEntry &) = delete;

    ChannelEntry(ChannelStorage *storage, std::string channel)
        : storage_(storage), channel_(std::move(channel)),
          buf_(storage_->LockChannel(channel_)),
          size_(storage_->channel2buffer_[channel_].size()) {}

    bool available() const { return buf_ != nullptr; }

    void *data() { return buf_; }
    std::size_t size() const { return size_; }
  };

  void *LockChannel(const std::string &channel, std::size_t size = 0) {
    if (channel_locked_[channel]) {
      return nullptr;
    }
    channel_locked_[channel] = true;
    if (size) {
      channel2buffer_[channel].resize(size);
    }
    return channel2buffer_[channel].data();
  }

  void UnlockChannel(const std::string &channel) {
    if (!channel_locked_[channel]) {
      throw std::logic_error("unlock channel unlocked");
    }
    channel_locked_[channel] = false;
  }
};

template <typename Protocol>
class EndpointProxy
    : public std::enable_shared_from_this<EndpointProxy<Protocol>> {
  using self_type = EndpointProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  struct Message {
    std::size_t channel_size;
    char channel[128];
    std::size_t msg_size;
  };

  asio::io_context &ctx_;
  typename Protocol::socket sock_;
  typename Protocol::endpoint endpoint_;
  AsyncIO<Protocol> asyncio_;
  ChannelStorage &channel_storage_;

  Message mbuf_;

  asio::error_code last_error_;

  EndpointProxy(asio::io_context &ctx, typename Protocol::socket sock,
                ChannelStorage &channel_storage)
      : ctx_(ctx), sock_(std::move(sock)), asyncio_(sock_),
        channel_storage_(channel_storage) {}

  EndpointProxy(asio::io_context &ctx, typename Protocol::endpoint endpoint,
                ChannelStorage &channel_storage)
      : ctx_(ctx), sock_(ctx_), endpoint_(std::move(endpoint)), asyncio_(sock_),
        channel_storage_(channel_storage) {}

public:
  void DispatchFailure(const asio::error_code &error) { last_error_ = error; }

  void RecvLoop() {
    asyncio_.Recv(
        &mbuf_, sizeof(mbuf_),
        [this, self = this->shared_from_this()]() {
          auto channel = std::string(mbuf_.channel, mbuf_.channel_size);
          auto buf = channel_storage_.LockChannel(channel, mbuf_.msg_size);
          asyncio_.Recv(
              buf, mbuf_.msg_size,
              [this, channel, self = this->shared_from_this()]() {
                channel_storage_.UnlockChannel(channel);
                RecvLoop();
              },
              [this, self = this->shared_from_this()](
                  const asio::error_code &error) { DispatchFailure(error); });
        },
        [this, self = this->shared_from_this()](const asio::error_code &error) {
          DispatchFailure(error);
        });
  }

  void Start() {
    if (endpoint_ == typename Protocol::endpoint()) {
      RecvLoop();
    } else {
      sock_.async_connect(endpoint_, [this, self = this->shared_from_this()](
                                         const asio::error_code &error) {
        if (error) {
          LOG(ERROR) << "connect failed, msg: " << error.message();
          DispatchFailure(error);
        }
      });
    }
  }

  static pointer_type Create(asio::io_context &ctx,
                             typename Protocol::socket sock,
                             ChannelStorage &s) {
    return pointer_type(new self_type(ctx, std::move(sock), s));
  }
  static pointer_type Create(asio::io_context &ctx,
                             typename Protocol::endpoint endpoint,
                             ChannelStorage &s) {
    return pointer_type(new self_type(ctx, std::move(endpoint), s));
  }
};

class ComponentComPlugin {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = EndpointProxy<Protocol>;

  Component *comp_;
  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  std::map<std::string, ConnectionConfig> connections_;
  std::unordered_map<std::string, std::shared_ptr<proxy_type>> endpoint2proxy_;

  ChannelStorage channel_storage_;

public:
  ComponentComPlugin(Component *comp, asio::io_context &ctx,
                     std::map<std::string, ConnectionConfig> connections)
      : comp_(comp), ctx_(ctx),
        acceptor_(ctx_, GSOCK_PREFIX "/" + comp->Identity() + ".sock"),
        timer_(ctx_), connections_(std::move(connections)) {}

  void Start() {
    acceptor_.async_accept(
        [this](const asio::error_code &error, typename Protocol::socket peer) {
          if (error == asio::error::operation_aborted) {
            return;
          }
          if (error) {
            LOG(ERROR) << "accept error, msg: " << error.message();
          } else {
            auto proxy =
                proxy_type::Create(ctx_, std::move(peer), channel_storage_);
            proxy->Start();
          }
        });
    timer_.expires_after(std::chrono::seconds(1));
    timer_.async_wait([this](const asio::error_code &error) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (error) {
        LOG(ERROR) << "timer error, msg: " << error.message();
      } else {
        for (auto &&item : connections_) {
          auto &&channel = item.first;
          auto &&conn = item.second;
          if (conn.src == comp_->Identity()) {
            for (auto &&dst : conn.dst) {
              if (!endpoint2proxy_.count(dst)) {
                endpoint2proxy_[dst] = proxy_type::Create(
                    ctx_, GSOCK_PREFIX "/" + dst + ".sock", channel_storage_);
              }
            }
          }
        }
      }
    });
  }
  void Shutdown() {
    acceptor_.cancel();
    timer_.cancel();
  }
};

class AsyncComponent : public Component {
  std::unique_ptr<ComponentComPlugin> com_;

public:
  using Component::Component;

  void AsyncComInit(void *ctx, const std::string &connections) override {
    com_ = std::make_unique<ComponentComPlugin>(
        this, *reinterpret_cast<asio::io_context *>(ctx),
        CfgFromString<std::map<std::string, ConnectionConfig>>(connections));
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }
};

} // namespace gsched
