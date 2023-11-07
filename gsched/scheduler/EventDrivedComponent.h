#pragma once
#include <functional>
#include <memory>

#include <asio.hpp>
#include <gsl/span>

#include "common.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class ComConn : public std::enable_shared_from_this<ComConn<Protocol>> {
  using pointer_type = std::shared_ptr<ComConn<Protocol>>;

  asio::io_context *ctx_;
  typename Protocol::socket sock_;

  asio::streambuf rbuf_;

  ComConn(asio::io_context *ctx, typename Protocol::socket sock)
      : ctx_(ctx), sock_(std::move(sock)) {}

public:
  void ReadBody(const Packet::Header &header) {
    if (header.type != Packet::PacketType::DATA) {
      OnFailure(asio::error::basic_errors::broken_pipe);
    } else if (rbuf_.size() >= header.size) {
      auto buf = rbuf_.data();
      if (OnPacket(header.size, buf.data())) {
        Start();
        rbuf_.consume(header.size);
      } else {
        OnFailure(asio::error::basic_errors::broken_pipe);
      }
    } else {
      asio::async_read(
          sock_, rbuf_, asio::transfer_at_least(header.size - rbuf_.size()),
          [this, header, self = this->shared_from_this()](
              const asio::error_code &error, std::size_t bytes_transferred) {
            if (error) {
              OnFailure(error);
            } else {
              ReadBody(header);
            }
          });
    }
  }

  void ReadHeader() {
    if (rbuf_.size() >= sizeof(Packet::Header)) {
      auto buf = rbuf_.data();
      Packet::Header header =
          *reinterpret_cast<const Packet::Header *>(buf.data());
      rbuf_.consume(sizeof(Packet::Header));
      ReadBody(header);
    } else {
      asio::async_read(
          sock_, rbuf_,
          asio::transfer_at_least(sizeof(Packet::Header) - rbuf_.size()),
          [this, self = this->shared_from_this()](
              const asio::error_code &error, std::size_t bytes_transferred) {
            if (error) {
              OnFailure(error);
            } else {
              ReadHeader();
            }
          });
    }
  }

  void Start() { ReadHeader(); }

  void OnFailure(const asio::error_code &ec) {}
  bool OnPacket(std::size_t len, const void *buf) {
    if (len < sizeof(Packet::DataRequest)) {
      return false;
    }
    const Packet::DataRequest *req =
        reinterpret_cast<const Packet::DataRequest *>(buf);
    std::string identity(req->identity, req->identity_size);
    return OnPacket(std::move(identity), len - sizeof(Packet::DataRequest),
                    req->data);
  }
  bool OnPacket(std::string identity, std::size_t len, const void *buf) {
    // TODO:
    return true;
  }

  static pointer_type Create(asio::io_context *ctx,
                             typename Protocol::socket sock) {
    return pointer_type(new ComConn(ctx, std::move(sock)));
  }
};

class ComPlugin {
  using Protocol = asio::local::stream_protocol;

  asio::io_context *ctx_;
  Protocol::acceptor acceptor_;
  // TODO:
  Protocol::endpoint endpoint_;

  Component *comp_;

public:
  ComPlugin(asio::io_context *ctx, Component *comp)
      : ctx_(ctx), acceptor_(*ctx_),
        endpoint_(GSOCK_PREFIX "/" + comp->Identity()), comp_(comp) {}

  void Start() {
    acceptor_.async_accept(endpoint_, [this](const asio::error_code &error,
                                             typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }
      if (!error) {
        LOG(WARNING) << "accept error, msg: " << error.message();
      } else {
        auto conn = ComConn<Protocol>::Create(ctx_, std::move(peer));
        conn->Start();
      }
      Start();
    });
  }
  void Shutdown() { acceptor_.cancel(); }
};

class IOComponent : public Component {
  std::unique_ptr<ComPlugin> com_;

public:
  using Component::Component;

  std::type_index TypeIndex() const override { return typeid(IOComponent); }

  void AsyncInit(void *ctx) override {
    com_ = std::make_unique<ComPlugin>(
        reinterpret_cast<asio::io_context *>(ctx), this);
  }
  void Start() override { com_->Start(); }
  void Shutdown() override { com_->Shutdown(); }

  void OnPacket(std::string channel,
                std::function<void(gsl::span<char> packet)> func) {}
};

} // namespace gsched
