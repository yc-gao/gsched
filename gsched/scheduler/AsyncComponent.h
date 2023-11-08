#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <system_error>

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
class ChannelProxy
    : public ProxyBase<Protocol, ChannelProxy<Protocol>>,
      public std::enable_shared_from_this<ChannelProxy<Protocol>> {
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
  asio::steady_timer timer_;

  Component *comp_;
  std::unordered_map<std::string, ConnectionConfig> connections_;
  std::unordered_map<std::string, std::vector<std::shared_ptr<proxy_type>>>
      channel2proxys_;

public:
  ComponentComPlugin(asio::io_context *ctx, Component *comp,
                     const std::string &connections)
      : ctx_(ctx),
        acceptor_(*ctx_, GSOCK_PREFIX "/" + comp->Identity() + ".sock"),
        timer_(*ctx_), comp_(comp),
        connections_(
            CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
                connections)) {}

  void Start(std::function<void(const std::error_code &)> cb) {
    acceptor_.async_accept(*ctx_, [this](const asio::error_code &error,
                                         typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (error) {
        LOG(ERROR) << "accept error, msg: " << error.message();
      } else {
        auto proxy = proxy_type::Create(*ctx_, std::move(peer));
        // TODO: register data callback
        proxy->StartReadLoop();
      }
    });

    timer_.expires_after(std::chrono::seconds(2));
    timer_.async_wait(
        [this, cb = std::move(cb)](const asio::error_code &error) {
          if (error) {
            cb(error);
          } else {
            for (auto &&item : connections_) {
              auto &&channel = item.first;
              auto &&conn = item.second;
              if (conn.src == comp_->Identity()) {
                for (auto &&dst : conn.dst) {
                  Protocol::endpoint endpoint(GSOCK_PREFIX "/" + dst + ".sock");
                  Protocol::socket sock(*ctx_);
                  sock.connect(endpoint);
                }
              }
            }
            cb(std::error_code());
          }
        });
  }
  void Shutdown() {
    timer_.cancel();
    acceptor_.cancel();
  }
};

class AsyncComponent : public Component {
  std::unique_ptr<ComponentComPlugin> com_;

public:
  using Component::Component;

  void AsyncComInit(void *ctx, const std::string &connections) override {
    com_ = std::make_unique<ComponentComPlugin>(
        reinterpret_cast<asio::io_context *>(ctx), this, connections);
  }
  void Start(std::function<void(const std::error_code &)> cb) override {
    com_->Start(std::move(cb));
  }
  void Shutdown() override { com_->Shutdown(); }
};

} // namespace gsched
