#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include <asio.hpp>
#include <gsl/span>

#include "AsyncIO.h"
#include "ChannelStorage.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class EndpointProxy
    : public std::enable_shared_from_this<EndpointProxy<Protocol>> {
  using self_type = EndpointProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;
  struct Header {
    char channel_name[128];
    std::size_t channel_size;
    std::size_t body_size;
  };

  ChannelStorage &storage_;

  typename Protocol::socket sock_;
  AsyncIO<Protocol> asyncio_;

  bool sendable_;
  Header header;

  EndpointProxy(ChannelStorage &storage, typename Protocol::socket sock)
      : storage_(storage), sock_(std::move(sock)), asyncio_(sock_),
        sendable_(false) {}

public:
  void StartRecv() {
    asyncio_.Recv(
        &header, sizeof(header),
        [this, self = this->shared_from_this()]() {
          std::string channel_name(header.channel_name, header.channel_size);
          auto &channel = storage_.buffer(channel_name);
          auto buf = channel.back(header.body_size);
          asyncio_.Recv(
              buf.data(), header.body_size,
              [this, &channel, self = this->shared_from_this()]() {
                channel.flip();
                StartRecv();
              },
              [this,
               self = this->shared_from_this()](const asio::error_code &error) {
                LOG(ERROR) << "recv body error, msg: " << error.message();
              });
        },
        [this, self = this->shared_from_this()](const asio::error_code &error) {
          LOG(ERROR) << "recv header error, msg: " << error.message();
        });
  }

  void StartConnect(typename Protocol::endpoint endpoint) {
    sock_.async_connect(endpoint, [this, self = this->shared_from_this()](
                                      const asio::error_code &error) {
      if (error) {
        LOG(ERROR) << "connect error, msg: " << error.message();
      } else {
        sendable_ = true;
      }
    });
  }

  void SendChannel(const std::string &channel_name) {
    auto &channel = storage_.buffer(channel_name);
    auto buf = channel.back();
    if (!sendable_) {
      channel.back_unref();
      LOG(ERROR) << "send channel failed, connect not established";
      return;
    }

    header.channel_size = channel_name.size();
    std::memcpy(header.channel_name, channel_name.data(), channel_name.size());
    header.body_size = buf.size();

    asyncio_.Send(
        &header, sizeof(header),
        [this, &channel, buf, self = this->shared_from_this()]() {
          asyncio_.Send(
              buf.data(), buf.size(),
              [this, &channel, self = this->shared_from_this()]() {
                channel.back_unref();
                sendable_ = true;
              },
              [this, &channel,
               self = this->shared_from_this()](const asio::error_code &error) {
                channel.back_unref();
                LOG(ERROR) << "send body failed, msg: " << error.message();
              });
        },
        [this, &channel,
         self = this->shared_from_this()](const asio::error_code &error) {
          channel.back_unref();
          LOG(ERROR) << "send header failed, msg: " << error.message();
        });

    sendable_ = false;
  }

  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

class ComPlugin {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = EndpointProxy<Protocol>;

  Component *comp_;
  ChannelStorage &storage_;
  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  std::unordered_map<std::string, ConnectionConfig> connections_;
  std::unordered_map<std::string, std::shared_ptr<proxy_type>> endpoint2proxy_;

public:
  ComPlugin(Component *comp, ChannelStorage &storage, asio::io_context &ctx,
            const std::string &conn)
      : comp_(comp), storage_(storage), ctx_(ctx),
        acceptor_(ctx_, GSOCK_PREFIX "/" + comp_->Identity() + ".sock"),
        timer_(ctx_),
        connections_(
            CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
                conn)) {}

  void Start() {
    acceptor_.async_accept(
        [this](const asio::error_code &error, typename Protocol::socket sock) {
          if (error == asio::error::operation_aborted) {
            return;
          }
          if (error) {
            LOG(ERROR) << "accept error, msg: " << error.message();
          } else {
            auto proxy = proxy_type::Create(storage_, std::move(sock));
            proxy->StartRecv();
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
          auto &&channel_name = item.first;
          auto &&conn = item.second;
          if (conn.src == comp_->Identity()) {
            for (auto &&dst : conn.dst) {
              if (!endpoint2proxy_.count(dst)) {
                Protocol::socket sock(ctx_);
                auto proxy = proxy_type::Create(storage_, std::move(sock));
                proxy->StartConnect(GSOCK_PREFIX "/" + dst + ".sock");
                endpoint2proxy_[dst] = std::move(proxy);
              }
            }
          }
        }
      }
    });
  }
  void Shutdown() {
    endpoint2proxy_.clear();
    timer_.cancel();
    acceptor_.cancel();
  }

  void SendChannel(const std::string &channel_name) {
    auto conn = connections_.find(channel_name);
    if (conn == connections_.end()) {
      LOG(ERROR) << "send channel failed, no channel to send";
      return;
    }
    auto &channel = storage_.buffer(channel_name);
    channel.back_ref();
    if (!channel.back_unref()) {
      channel.flip();
      for (auto &&dst : conn->second.dst) {
        auto peer = endpoint2proxy_.find(dst);
        if (peer == endpoint2proxy_.end()) {
          LOG(ERROR) << "send channel failed, no endpoints to send";
          continue;
        }
        channel.back_ref();
        peer->second->SendChannel(channel_name);
      }
    }
  }
};

} // namespace gsched
