#pragma once
#include <functional>
#include <memory>

#include <asio.hpp>
#include <gsl/span>

#include "EventLoop.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class ChannelProxy : public ProxyBase<Protocol, ChannelProxy<Protocol>>,
                     std::enable_shared_from_this<ChannelProxy<Protocol>> {
  using self_type = ChannelProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  asio::io_context &ctx_;
  typename Protocol::socket sock_;

  ChannelProxy(asio::io_context &ctx, typename Protocol::socket sock)
      : ctx_(ctx), sock_(std::move(sock)),
        ProxyBase<Protocol, ChannelProxy<Protocol>>(ctx_, sock_) {}

public:
  void StartReadLoop() { this->ReadLoop(); }
  static pointer_type Create(asio::io_context &ctx,
                             typename Protocol::socket sock) {
    return pointer_type(new self_type(ctx, std::move(sock)));
  }
  pointer_type RefSelf() override { return this->shared_from_this(); }
};

class ComponentComPlugin {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = ChannelProxy<Protocol>;

  asio::io_context *ctx_;
  Protocol::acceptor acceptor_;

  Component *comp_;
  std::unordered_map<std::string, ConnectionConfig> connections_;
  std::unordered_map<std::string, std::vector<std::shared_ptr<proxy_type>>>
      channel2proxys_;

public:
  ComponentComPlugin(asio::io_context *ctx, Component *comp,
                     const std::string &connections)
      : ctx_(ctx),
        acceptor_(*ctx_, GSOCK_PREFIX "/" + comp->Identity() + ".sock"),
        comp_(comp),
        connections_(
            CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
                connections)) {}

  void Start() {
    acceptor_.async_accept(*ctx_, [this](const asio::error_code &error,
                                         typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (error) {
        LOG(ERROR) << "accept error, msg: " << error.message();
      } else {
        auto proxy = ChannelProxy<Protocol>::Create(*ctx_, std::move(peer));
        // TODO: register data callback
        proxy->StartReadLoop();
      }
    });
    // for (auto &&conn : connections_) {
    //   if (conn.second.src == comp_->Identity()) {
    //     for (auto &&endpoint : conn.second.dst) {
    //       auto channel = conn.first;
    //       std::shared_ptr<Protocol::socket> sock(new
    //       Protocol::socket(*ctx_)); sock->async_connect(
    //           GSOCK_PREFIX "/" + endpoint + ".sock",
    //           [this, sock, channel](const asio::error_code &error) {
    //             if (error) {
    //               LOG(ERROR) << "connect failure, msg: " << error.message();
    //             } else {
    //               channel2proxys_[channel].emplace_back(
    //                   proxy_type::Create(*ctx_, std::move(*sock)));
    //             }
    //           });
    //     }
    //   }
    // }
  }
  void Shutdown() { acceptor_.cancel(); }
};

class AsyncComponent : public Component {
  std::unique_ptr<ComponentComPlugin> com_;

public:
  using Component::Component;

  void AsyncComInit(void *ctx, const std::string &connections) override {
    com_ = std::make_unique<ComponentComPlugin>(
        reinterpret_cast<asio::io_context *>(ctx), this, connections);
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }
};

} // namespace gsched
