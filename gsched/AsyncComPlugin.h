#pragma once
#include <memory>
#include <string>
#include <vector>

#include <asio.hpp>
#include <gsl/span>

#include "AppConfig.h"
#include "gsched/common.h"

namespace gsched {

template <typename Protocol>
class EndpointProxy
    : public std::enable_shared_from_this<EndpointProxy<Protocol>> {
  using self_type = EndpointProxy<Protocol>;
  using pointer_type = std::shared_ptr<self_type>;

  struct Packet {
    std::size_t channel_size;
    char channel[128];
    std::size_t packet_size;
  };

  typename Protocol::socket sock_;

  std::vector<char> buf_;

  EndpointProxy(typename Protocol::socket sock) : sock_(std::move(sock)) {}

public:
  void StartRecv() {
    buf_.resize(sizeof(Packet));
    asio::async_read(
        sock_, asio::buffer(buf_),
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
          if (error) {
            LOG(ERROR) << "EndpointProxy recv header failed, msg: "
                       << error.message();
          } else {
            const Packet *packet =
                reinterpret_cast<const Packet *>(buf_.data());
            std::string channel(packet->channel, packet->channel_size);

            if (packet->packet_size) {
              buf_.resize(packet->packet_size);
              asio::async_read(
                  sock_, asio::buffer(buf_),
                  [this, self = this->shared_from_this()](
                      const asio::error_code &error,
                      std::size_t bytes_transferred) {
                    if (error) {
                      LOG(ERROR) << "EndpointProxy recv body failed, msg: "
                                 << error.message();
                    } else {

                      StartRecv();
                    }
                  });

            } else {
              StartRecv();
            }
          }
        });
  }

  typename Protocol::socket &Socket() { return sock_; }
  template <typename... Args> static pointer_type Create(Args &&...args) {
    return pointer_type(new self_type(std::forward<Args>(args)...));
  }
};

class AsyncComPlugin {
  using Protocol = asio::local::stream_protocol;
  using proxy_type = EndpointProxy<Protocol>;

  std::string identity_;
  NodeConfig::Entry node_cfg_;
  ConnConfig conn_cfg_;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

public:
  AsyncComPlugin(std::string identity, NodeConfig::Entry node_cfg,
                 ConnConfig conn_cfg, asio::io_context &ctx)
      : identity_(std::move(identity)), node_cfg_(std::move(node_cfg)),
        conn_cfg_(std::move(conn_cfg)), ctx_(ctx),
        acceptor_(ctx_, GSCHED_PREFIX "/" + identity_ + ".sock") {}

  void Start() {
    acceptor_.async_accept([this](const asio::error_code &error,
                                  Protocol::socket peer) {
      if (error) {
        LOG(ERROR) << "AsyncComPlugin accept failed, msg: " << error.message();
      } else {
        auto proxy = proxy_type::Create(std::move(peer));
        proxy->StartRecv();
      }
    });
  }
  void Shutdown() { acceptor_.cancel(); }

  gsl::span<char> Fetch(const std::string &channel) { return {}; }
  void Consume(const std::string &channel_name) {}

  gsl::span<char> Prepare(const std::string &channel_name, std::size_t size) {
    return {};
  }
  void Commit(const std::string &channel) {}
};

} // namespace gsched
