#pragma once
#include <asio.hpp>

#include <functional>
#include <memory>

#include "AppConfig.h"
#include "Process.h"
#include "logging.h"

namespace gsched {

namespace {

struct Packet {
  enum { CONNECT, DISCONNECT, REQUEST, REPORT } type;
  union {
    char identity[128]; // for CONNECT
  };
};

} // namespace

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;
  asio::io_context ctx_;
  Protocol::socket socket_;

  std::string server_;
  std::vector<char> wbuf_;

public:
  SchedulerClient(const std::string &server, const std::string &node)
      : server_(server), socket_(ctx_) {
    Start();
  }

  void Start() {
    // TODO
  }

  void Shutdown() { ctx_.stop(); }
  void Run() { ctx_.run(); }
};

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;
  class ClientProxy : public std::enable_shared_from_this<ClientProxy> {
    using Pointer = std::shared_ptr<ClientProxy>;

    asio::io_context &ctx_;
    Protocol::socket socket_;
    std::vector<std::size_t> rbuf_;

    std::function<bool(const char *, Pointer)> conn_callback_;
    std::function<void()> disconn_cakkback_;
    std::function<void()> failure_callback_;
    std::function<bool()> request_callback_;
    std::function<bool()> report_callback_;

  public:
    ClientProxy(asio::io_context &ctx, Protocol::socket peer)
        : ctx_(ctx), socket_(std::move(peer)) {}

    void Start() {
      rbuf_.resize(sizeof(std::size_t));
      asio::async_read(
          socket_, asio::buffer(rbuf_),
          asio::transfer_exactly(sizeof(std::size_t)),
          [this, self = this->shared_from_this()](
              const asio::error_code &error, std::size_t bytes_transferred) {
            if (error) {
              LOG(WARNING) << error.message();
              OnFailure(error);
              return;
            }
            if (bytes_transferred != sizeof(std::size_t)) {
              LOG(WARNING) << "read metadata failed";
              OnFailure();
              return;
            }
            std::size_t packet_size =
                *reinterpret_cast<std::size_t *>(rbuf_.data());
            rbuf_.resize(packet_size);
            asio::async_read(
                socket_, asio::buffer(rbuf_),
                asio::transfer_exactly(packet_size),
                [this, packet_size, self = this->shared_from_this()](
                    const asio::error_code &error,
                    std::size_t bytes_transferred) {
                  if (error) {
                    LOG(WARNING) << error.message();
                    OnFailure(error);
                    return;
                  }
                  if (bytes_transferred != packet_size) {
                    LOG(WARNING) << "read packet failed";
                    OnFailure();
                    return;
                  }
                  if (OnPacket(packet_size, rbuf_.data())) {
                    Start();
                  }
                });
          });
    }

    bool OnPacket(std::size_t packet_size, void *buffer) {
      if (packet_size < sizeof(Packet)) {
        LOG(WARNING) << "read broken packet";
        OnFailure();
        return false;
      }

      Packet *packet = reinterpret_cast<Packet *>(buffer);
      switch (packet->type) {
      case Packet::CONNECT:
        return OnConnect(packet_size, packet);
        break;
      case Packet::DISCONNECT:
        OnDisconnect();
        return false;
        break;
      case Packet::REQUEST:
        return OnRequest();
        break;
      case Packet::REPORT:
        return OnReport();
        break;
      default:
        return false;
        break;
      }
    }

    void OnConnect(std::function<bool(const char *, Pointer)> func) {
      conn_callback_ = std::move(func);
    }
    bool OnConnect(std::size_t packet_size, Packet *packet) {
      if (conn_callback_) {
        return conn_callback_(packet->identity, this->shared_from_this());
      }
      return true;
    }

    void OnFailure(std::function<void()> func) {
      failure_callback_ = std::move(func);
    }
    void OnFailure(const asio::error_code &errc) { OnFailure(); }
    void OnFailure() {
      if (failure_callback_) {
        failure_callback_();
      }
    }

    void OnDisconnect(std::function<void()> func) {
      disconn_cakkback_ = std::move(func);
    }
    void OnDisconnect() {
      if (disconn_cakkback_) {
        disconn_cakkback_();
      }
    }

    void OnRequest(std::function<bool()> func) {
      request_callback_ = std::move(func);
    }
    bool OnRequest() {
      if (request_callback_) {
        return request_callback_();
      }
      return true;
    }

    void OnReport(std::function<bool()> func) {
      report_callback_ = std::move(func);
    }
    bool OnReport() {
      if (report_callback_) {
        return report_callback_();
      }
      return true;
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
          client->OnConnect([this](const char *identity,
                                   std::shared_ptr<ClientProxy> client) {
            return HandleConnect(identity, std::move(client));
          });
          client->Start();
          Start();
        });
  }

  bool HandleConnect(const char *identity,
                     std::shared_ptr<ClientProxy> client) {
    client->OnFailure([this, client]() { HandleFailure(client); });
    client->OnDisconnect([this, client]() { HandleDisconnect(client); });

    client->OnRequest([this, client]() { return HandleRequest(client); });
    client->OnReport([this, client]() { return HandleReport(client); });
    return true;
  }
  void HandleDisconnect(std::shared_ptr<ClientProxy> client) {}
  void HandleFailure(std::shared_ptr<ClientProxy> client) {}

  bool HandleRequest(std::shared_ptr<ClientProxy> client) { return true; }
  bool HandleReport(std::shared_ptr<ClientProxy> client) { return true; }

  void Shutdown() { ctx_.stop(); }
  void Run() { ctx_.run(); }
};

} // namespace gsched
