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
class EndpointProxy
    : public ProxyBase<Protocol, EndpointProxy<Protocol>>,
      public std::enable_shared_from_this<EndpointProxy<Protocol>> {
  using self_type = EndpointProxy<Protocol>;
  using proxy_type = ProxyBase<Protocol, self_type>;
  using pointer_type = std::shared_ptr<self_type>;

  asio::io_context &ctx_;
  typename Protocol::socket sock_;
  typename Protocol::endpoint endpoint_;

  EndpointProxy(asio::io_context &ctx, typename Protocol::socket sock)
      : ctx_(ctx), sock_(std::move(sock)), proxy_type(ctx_, sock_) {}

  EndpointProxy(asio::io_context &ctx, typename Protocol::endpoint endpoint)
      : ctx_(ctx), sock_(ctx_), endpoint_(std::move(endpoint)),
        proxy_type(ctx_, sock_) {}

public:
  void OnData(std::function<void(const std::string &channel, const void *,
                                 std::size_t size)>
                  func) {
    proxy_type::OnFire(
        [this, func = std::move(func)](const void *buf, std::size_t size) {
          const Packet::FirePacket *packet =
              reinterpret_cast<const Packet::FirePacket *>(buf);
          if (packet->type == Packet::FireType::DATA) {
            func(std::string(packet->channel, packet->channel_size),
                 packet->data, size - sizeof(*packet));
            return true;
          } else {
            LOG(ERROR) << "OnFire callback: undefined fire type, type: "
                       << static_cast<int>(packet->type);
            proxy_type::OnFailure(asio::error::basic_errors::broken_pipe);
            return false;
          }
        });
  }
  void Start() {
    if (endpoint_ == typename Protocol::endpoint()) {
      sock_.async_connect(
          endpoint_, [this, self = RefSelf()](const asio::error_code &error) {
            if (error) {
              LOG(ERROR) << "connect failed, msg: " << error.message();
              proxy_type::OnFailure(error);
            }
          });
    } else {
      proxy_type::ReadLoop();
    }
  }

  pointer_type RefSelf() override { return this->shared_from_this(); }

  static pointer_type Create(asio::io_context &ctx,
                             typename Protocol::socket sock) {
    return pointer_type(new self_type(ctx, std::move(sock)));
  }
  static pointer_type Create(asio::io_context &ctx,
                             typename Protocol::endpoint endpoint) {
    return pointer_type(new self_type(ctx, std::move(endpoint)));
  }
};

class ComponentComPlugin {
  using Protocol = asio::local::stream_protocol;

  using proxy_type = EndpointProxy<Protocol>;

  Component *comp_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  std::unordered_map<std::string, ConnectionConfig> connections_;
  std::unordered_map<std::string, std::shared_ptr<proxy_type>> endpoint2proxy_;

  std::unordered_map<std::string, std::vector<char>> channel2buf_;

public:
  ComponentComPlugin(Component *comp, asio::io_context &ctx,
                     const std::string &connections)
      : comp_(comp), ctx_(ctx),
        acceptor_(ctx_, GSOCK_PREFIX "/" + comp_->Identity() + ".sock"),
        timer_(ctx_),
        connections_(
            CfgFromString<std::unordered_map<std::string, ConnectionConfig>>(
                connections)) {}

  void Start() {
    acceptor_.async_accept(ctx_, [this](const asio::error_code &error,
                                        typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (error) {
        LOG(ERROR) << "accept error, msg: " << error.message();
      } else {
        auto proxy = proxy_type::Create(ctx_, std::move(peer));
        proxy->OnData([this](const std::string &channel, const void *ptr,
                             std::size_t size) {
          auto &buf = channel2buf_[channel];
          buf.resize(size);
          std::memcpy(buf.data(), ptr, size);
        });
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
                endpoint2proxy_[dst] =
                    proxy_type::Create(ctx_, GSOCK_PREFIX "/" + dst + ".sock");
              }
            }
          }
        }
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
        this, *reinterpret_cast<asio::io_context *>(ctx), connections);
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }
};

} // namespace gsched
