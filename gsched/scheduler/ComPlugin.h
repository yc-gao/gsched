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

  struct ChannelHeader {
    char channel[128];
    std::size_t channel_size;
    std::size_t size;
  };

  typename Protocol::socket sock_;
  AsyncIO<Protocol> asyncio_;
  ChannelStorage &storage_;

  ChannelHeader header_;
  std::vector<char> rbuf_;

  EndpointProxy(typename Protocol::socket sock, ChannelStorage &storage)
      : sock_(std::move(sock)), asyncio_(sock_), storage_(storage) {}

public:
  void StartRecv() {
    asyncio_.Recv(
        &header_, sizeof(header_),
        [this, self = this->shared_from_this()]() {
          std::string channel(header_.channel, header_.channel_size);
          rbuf_.resize(header_.size);
          asyncio_.Recv(
              rbuf_.data(), rbuf_.size(),
              [this, self = this->shared_from_this()]() {
                // TODO: commit new packet
              },
              [this,
               self = this->shared_from_this()](const asio::error_code &error) {
                LOG(ERROR) << "recv channel body failed, msg: "
                           << error.message();
              });
        },
        [this, self = this->shared_from_this()](const asio::error_code &error) {
          LOG(ERROR) << "recv channel header failed, msg: " << error.message();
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

  gsched::ConnConfig conn_cfg_;

  ChannelStorage storage_;

public:
  ComPlugin(Component *comp, asio::io_context &ctx, gsched::ConnConfig conn_cfg)
      : comp_(comp), ctx_(ctx),
        acceptor_(ctx_, GSOCK_PREFIX "/" + comp_->Identity() + ".sock"),
        timer_(ctx_), conn_cfg_(std::move(conn_cfg)) {}

  void StartAccept() {
    acceptor_.async_accept(
        [this](const asio::error_code &error, typename Protocol::socket peer) {
          if (error == asio::error::operation_aborted) {
            return;
          }
          if (error) {
            LOG(ERROR) << "accept error, msg: " << error.message();
          } else {
            auto proxy = proxy_type::Create(std::move(peer), storage_);
            proxy->StartRecv();
          }
          StartAccept();
        });
  }
  void Start() { StartAccept(); }
  void Shutdown() { acceptor_.cancel(); }

  gsl::span<char> Fetch(const std::string &channel) { return {}; }
  void Consume(const std::string &channel_name) {}

  gsl::span<char> Prepare(const std::string &channel_name, std::size_t size) {
    return {};
  }
  void Commit(const std::string &channel) {}
};

} // namespace gsched
