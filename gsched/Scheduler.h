#pragma once
#include <asio.hpp>

#include <functional>
#include <memory>

#include "AppConfig.h"
#include "Process.h"
#include "logging.h"

namespace gsched {

struct Packet {
  struct Header {
    std::size_t size;
    enum { CONNECT, DISCONNECT, REQUEST, REPORT, RESPONSE } type;
  };
  struct ConnectRequest {
    std::size_t size;
    char identity[128];
  };
  struct Response {
    int error_code;
  };

  static void make_connect(std::size_t size, void *buf,
                           const std::string &identity) {
    CHECK(size >= sizeof(Header) + sizeof(ConnectRequest) &&
          sizeof(ConnectRequest::identity) <= identity.size())
        << "make connect packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = Header::CONNECT;
    header->size = size - sizeof(*header);
    ConnectRequest *req =
        reinterpret_cast<ConnectRequest *>((char *)buf + sizeof(*header));
    req->size = identity.size();
    std::memcpy(req->identity, identity.data(), identity.size());
  }
  static void make_response(std::size_t size, void *buf, int code) {
    CHECK(size >= sizeof(Header) + sizeof(Response))
        << "make response packet failed";
    Header *header = reinterpret_cast<Header *>(buf);
    header->type = Header::RESPONSE;
    header->size = size - sizeof(*header);
    Response *resp =
        reinterpret_cast<Response *>((char *)buf + sizeof(*header));
    resp->error_code = code;
  }
};

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;

  class ServerProxy : public std::enable_shared_from_this<ServerProxy> {
    using Pointer = std::shared_ptr<ServerProxy>;

    asio::io_context &ctx_;
    Protocol::socket &socket_;
    Protocol::endpoint endpoint_;

    std::function<void(Pointer)> failure_callback_;
    std::function<bool(Pointer)> conn_callback_;
    std::function<bool(Pointer)> resp_callback_;

    std::string identity_;
    std::vector<char> buf_;

  public:
    ServerProxy(asio::io_context &ctx, Protocol::socket &socket,
                const Protocol::endpoint &endpoint, const std::string &identity)
        : ctx_(ctx), socket_(socket), endpoint_(endpoint), identity_(identity) {
    }

    void Start() {
      socket_.async_connect(endpoint_, [this, self = this->shared_from_this()](
                                           const asio::error_code &ec) {
        if (ec) {
          LOG(WARNING) << "connect failed: " << ec.message();
          OnFailure();
          return;
        }
        DoConnect();
      });
    }

    void DoConnect() {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::ConnectRequest));
      Packet::make_connect(buf_.size(), buf_.data(), identity_);

      asio::async_write(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              OnFailure();
              return;
            }
            buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
            asio::async_read(
                socket_, asio::buffer(buf_), asio::transfer_all(),
                [this, self = this->shared_from_this()](
                    const asio::error_code &ec, std::size_t bytes_transferred) {
                  if (ec || bytes_transferred != buf_.size()) {
                    OnFailure();
                    return;
                  }
                  Packet::Header *header =
                      reinterpret_cast<Packet::Header *>(buf_.data());
                  Packet::Response *body = reinterpret_cast<Packet::Response *>(
                      buf_.data() + sizeof(Packet::Header));
                  if (body->error_code) {
                    LOG(WARNING)
                        << "connect failed, error code: " << body->error_code;
                    OnFailure();
                    return;
                  }
                  OnConnect();
                });
          });
    }

    void DoRunning() {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      asio::async_read(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              OnFailure();
              return;
            }
            Packet::Header *header =
                reinterpret_cast<Packet::Header *>(buf_.data());
            Packet::Response *body = reinterpret_cast<Packet::Response *>(
                buf_.data() + sizeof(Packet::Header));
            OnResponse(*body);
          });
    }

    void OnFailure(std::function<void(Pointer)> func) {
      failure_callback_ = std::move(func);
    }
    void OnConnect(std::function<bool(Pointer)> func) {
      conn_callback_ = std::move(func);
    }
    void OnResponse(std::function<bool(Pointer)> func) {
      resp_callback_ = std::move(func);
    }

    void OnFailure() {
      if (failure_callback_) {
        failure_callback_(this->shared_from_this());
      }
    }
    void OnConnect() {
      if (conn_callback_ && conn_callback_(this->shared_from_this())) {
        DoRunning();
      }
    }
    void OnResponse(const Packet::Response &resp) {
      if (resp_callback_ && resp_callback_(this->shared_from_this())) {
        // TODO: do something with resp
        DoRunning();
      }
    }

    static Pointer Create(asio::io_context &ctx, Protocol::socket &socket,
                          const Protocol::endpoint &endpoint,
                          const std::string &identity) {
      return Pointer(new ServerProxy(ctx, socket, endpoint, identity));
    }
  };

  asio::io_context ctx_;
  Protocol::socket socket_;

  std::string server_;
  std::string node_;
  std::vector<char> wbuf_;

public:
  SchedulerClient(const std::string &server, const std::string &node)
      : server_(server), node_(node), socket_(ctx_) {
    Start();
  }

  void Start() {
    auto proxy = ServerProxy::Create(ctx_, socket_, server_, node_);
    proxy->OnFailure([this](auto proxy) { HandleFailure(std::move(proxy)); });
    proxy->OnConnect(
        [this](auto proxy) { return HandleConnect(std::move(proxy)); });
    proxy->Start();
  }

  void HandleFailure(std::shared_ptr<ServerProxy> proxy) {
    // TODO
  }
  bool HandleConnect(std::shared_ptr<ServerProxy> proxy) {
    // TODO
    return false;
  }
  void HandleDisconnect(std::shared_ptr<ServerProxy> proxy) {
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
    std::vector<std::size_t> buf_;

    std::function<void(Pointer)> failure_callback_;
    std::function<bool(Pointer)> conn_callback_;
    std::function<bool(Pointer)> request_callback_;
    std::function<bool(Pointer)> report_callback_;
    std::function<void(Pointer)> disconn_callback_;

  public:
    ClientProxy(asio::io_context &ctx, Protocol::socket peer)
        : ctx_(ctx), socket_(std::move(peer)) {}

    void Start() {
      buf_.resize(sizeof(Packet::Header));
      asio::async_read(
          socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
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
            asio::async_read(socket_, asio::buffer(buf_),
                             asio::transfer_exactly(buf_.size()),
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
      case Packet::Header::CONNECT:
        OnConnect(header.size, buffer);
        break;
      case Packet::Header::DISCONNECT:
        OnDisconnect(header.size, buffer);
        break;
      case Packet::Header::REQUEST:
        OnRequest(header.size, buffer);
        break;
      case Packet::Header::REPORT:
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
    void OnRequest(std::function<bool(Pointer)> func) {
      request_callback_ = std::move(func);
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
    void OnConnect(std::size_t packet_size, void *packet) {
      if (packet_size != sizeof(Packet::ConnectRequest)) {
        LOG(WARNING) << "broken packet";
        return;
      }
      // TODO: do something with packet
      // 1. get endpoint name...
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      Packet::make_response(buf_.size(), buf_.data(), 0);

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
    void OnRequest(std::size_t packet_size, void *packet) {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      Packet::make_response(buf_.size(), buf_.data(), 0);

      asio::async_write(
          socket_, asio::buffer(buf_), asio::transfer_all(),
          [this, self = this->shared_from_this()](
              const asio::error_code &ec, std::size_t bytes_transferred) {
            if (ec || bytes_transferred != buf_.size()) {
              LOG(WARNING) << "disconnect exception";
              return;
            }
            if (request_callback_ &&
                request_callback_(this->shared_from_this())) {
              // maybe blocking for response
              Start();
            }
          });
    }
    void OnReport(std::size_t packet_size, void *packet) {
      buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
      Packet::make_response(buf_.size(), buf_.data(), 0);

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
      Packet::make_response(buf_.size(), buf_.data(), 0);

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
          client->OnConnect([this](std::shared_ptr<ClientProxy> client) {
            return HandleConnect(std::move(client));
          });
          client->Start();
          Start();
        });
  }

  bool HandleConnect(std::shared_ptr<ClientProxy> client) {
    client->OnFailure(
        [this](std::shared_ptr<ClientProxy> client) { HandleFailure(client); });
    client->OnDisconnect([this](std::shared_ptr<ClientProxy> client) {
      HandleDisconnect(client);
    });

    client->OnRequest([this](std::shared_ptr<ClientProxy> client) {
      return HandleRequest(client);
    });
    client->OnReport([this](std::shared_ptr<ClientProxy> client) {
      return HandleReport(client);
    });
    return true;
  }

  void HandleDisconnect(std::shared_ptr<ClientProxy> client) {
    // TODO
  }
  void HandleFailure(std::shared_ptr<ClientProxy> client) {
    // TODO
  }

  bool HandleRequest(std::shared_ptr<ClientProxy> client) {
    // TODO
    return false;
  }
  bool HandleReport(std::shared_ptr<ClientProxy> client) {
    // TODO
    return false;
  }

  void Shutdown() { ctx_.stop(); }
  void Run() { ctx_.run(); }
};

} // namespace gsched
