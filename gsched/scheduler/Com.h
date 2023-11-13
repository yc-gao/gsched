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

  Header header;

  EndpointProxy(ChannelStorage &storage, typename Protocol::socket sock)
      : storage_(storage), sock_(std::move(sock)), asyncio_(sock_) {}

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
  }
  void Shutdown() {}

  void SendChannel(const std::string &channel_name) {}
};

} // namespace gsched
