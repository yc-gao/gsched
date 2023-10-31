#pragma once
#include <functional>
#include <memory>
#include <vector>

#include <asio.hpp>

#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/logging.h"

namespace gsched {

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  class ClientProxy : public std::enable_shared_from_this<ClientProxy> {
    using Pointer = std::shared_ptr<ClientProxy>;

    asio::io_context &ctx_;
    Protocol::socket socket_;
    std::vector<std::size_t> buf_;

    std::function<void(Pointer)> failure_callback_;
    std::function<bool(Pointer)> conn_callback_;
    std::function<bool(Pointer)> askrun_callback_;
    std::function<bool(Pointer)> report_callback_;
    std::function<void(Pointer)> disconn_callback_;

  public:
    ClientProxy(asio::io_context &ctx, Protocol::socket peer)
        : ctx_(ctx), socket_(std::move(peer)) {}

    void Start() {
      buf_.resize(sizeof(Packet::Header));
      asio::async_read(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &error, std::size_t bytes_transferred) {
            if (error || bytes_transferred != buf_.size()) {
              LOG(WARNING) << error.message();
              OnFailure();
              return;
            }
            Packet::Header header =
                *reinterpret_cast<Packet::Header *>(buf_.data());
            buf_.resize(header.size);
            asio::async_read(socket_, asio::buffer(buf_), asio::transfer_all(),
                             [this, header, self = this->shared_from_this()](
                                 const asio::error_code &error,
                                 std::size_t bytes_transferred) {
                               if (error || bytes_transferred != buf_.size()) {
                                 LOG(WARNING) << error.message();
                                 OnFailure();
                                 return;
                               }
                               OnPacket(header, buf_.data());
                             });
          });
    }

    void OnPacket(Packet::Header header, void *buffer) {
      switch (header.type) {
      case Packet::PacketType::CONNECT:
        OnConnect(header.size, buffer);
        break;
      case Packet::PacketType::DISCONNECT:
        OnDisconnect(header.size, buffer);
        break;
      case Packet::PacketType::ASKRUN:
        OnAskRun(header.size, buffer);
        break;
      case Packet::PacketType::REPORT:
        OnReport(header.size, buffer);
        break;
      default:
        break;
      }
    }

    void OnFailure(std::function<void(Pointer)> func) {
      failure_callback_ = std::move(func);
    }
    void OnConnect(std::function<bool(Pointer)> func) {
      conn_callback_ = std::move(func);
    }
    void OnAskRun(std::function<bool(Pointer)> func) {
      askrun_callback_ = std::move(func);
    }
    void OnReport(std::function<bool(Pointer)> func) {
      report_callback_ = std::move(func);
    }
    void OnDisconnect(std::function<void(Pointer)> func) {
      disconn_callback_ = std::move(func);
    }

    void OnFailure() {
      if (failure_callback_) {
        failure_callback_(this->shared_from_this());
      }
    }
    void OnConnect(std::size_t packet_size, void *buf) {
      if (packet_size != sizeof(Packet::ConnectRequest)) {
        LOG(WARNING) << "broken packet";
        return;
      }
      Packet::ConnectRequest *packet =
          reinterpret_cast<Packet::ConnectRequest *>(buf);

      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      Packet::make_response(buf_.size(), buf_.data(),
                            Packet::PacketType::CONNECT, 0);

      asio::async_write(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              LOG(WARNING) << "connect exception";
              return;
            }
            if (conn_callback_ && conn_callback_(this->shared_from_this())) {
              Start();
            }
          });
    }
    void OnAskRun(std::size_t packet_size, void *packet) {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      Packet::make_response(buf_.size(), buf_.data(),
                            Packet::PacketType::ASKRUN, 0);

      asio::async_write(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              LOG(WARNING) << "disconnect exception";
              return;
            }
            if (askrun_callback_ &&
                askrun_callback_(this->shared_from_this())) {
              // maybe blocking for response
              Start();
            }
          });
    }
    void OnReport(std::size_t packet_size, void *packet) {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      Packet::make_response(buf_.size(), buf_.data(),
                            Packet::PacketType::REPORT, 0);

      asio::async_write(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              LOG(WARNING) << "disconnect exception";
              return;
            }
            if (report_callback_ &&
                report_callback_(this->shared_from_this())) {
              Start();
            }
          });
    }
    void OnDisconnect(std::size_t packet_size, void *packet) {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      Packet::make_response(buf_.size(), buf_.data(),
                            Packet::PacketType::DISCONNECT, 0);

      asio::async_write(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              LOG(WARNING) << "disconnect exception";
              return;
            }
            if (disconn_callback_) {
              disconn_callback_(this->shared_from_this());
            }
          });
    }

    static Pointer Create(asio::io_context &ctx, Protocol::socket peer) {
      return Pointer(new ClientProxy(ctx, std::move(peer)));
    }
  };

  asio::io_context ctx_;
  Protocol::acceptor acceptor_;
  const AppConfig &app_cfg_;

public:
  SchedulerServer(const AppConfig &cfg)
      : acceptor_(ctx_, "/tmp/scheduler.sock"), app_cfg_(cfg) {
    acceptor_.set_option(asio::socket_base::reuse_address(true));
    Start();
  }

  void Start() {
    acceptor_.async_accept(
        ctx_, [this](const asio::error_code &error, Protocol::socket peer) {
          if (error) {
            LOG(WARNING) << error.message();
            return;
          }
          auto client = ClientProxy::Create(ctx_, std::move(peer));
          client->OnFailure([this](std::shared_ptr<ClientProxy> client) {
            HandleFailure(client);
          });
          client->OnConnect([this](std::shared_ptr<ClientProxy> client) {
            return HandleConnect(std::move(client));
          });
          client->Start();
          Start();
        });
  }

  void HandleFailure(std::shared_ptr<ClientProxy> client) {
    // TODO
  }

  bool HandleConnect(std::shared_ptr<ClientProxy> client) {
    client->OnAskRun([this](std::shared_ptr<ClientProxy> client) {
      return HandleAskRun(client);
    });
    client->OnReport([this](std::shared_ptr<ClientProxy> client) {
      return HandleReport(client);
    });
    client->OnDisconnect([this](std::shared_ptr<ClientProxy> client) {
      HandleDisconnect(client);
    });
    return true;
  }

  bool HandleAskRun(std::shared_ptr<ClientProxy> client) {
    // TODO
    return false;
  }
  bool HandleReport(std::shared_ptr<ClientProxy> client) {
    // TODO
    return false;
  }
  void HandleDisconnect(std::shared_ptr<ClientProxy> client) {
    // TODO
  }

  void Shutdown() { ctx_.stop(); }
  void Run() { ctx_.run(); }
};

} // namespace gsched
