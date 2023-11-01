#pragma once
#include <functional>
#include <memory>
#include <vector>

#include <asio.hpp>

#include "Scheduler.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Process.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class ClientProxy : public std::enable_shared_from_this<ClientProxy<Protocol>> {
  using Pointer = std::shared_ptr<ClientProxy>;

  asio::io_context &ctx_;
  typename Protocol::socket socket_;
  std::vector<std::size_t> buf_;

  std::string name_;

  std::function<void(Pointer)> failure_callback_;
  std::function<void(Pointer)> conn_callback_;
  std::function<void(Pointer)> askrun_callback_;
  std::function<void(Pointer)> rundone_callback_;
  std::function<void(Pointer)> disconn_callback_;

public:
  ClientProxy(asio::io_context &ctx, typename Protocol::socket peer)
      : ctx_(ctx), socket_(std::move(peer)) {}

  const std::string &GetName() const { return name_; }
  void SetName(std::string name) { name_ = std::move(name); }

  void Start() {
    buf_.resize(sizeof(Packet::Header));
    asio::async_read(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &error,
                                                std::size_t bytes_transferred) {
          if (error || bytes_transferred != buf_.size()) {
            LOG(WARNING) << "recv error, msg: " << error.message()
                         << ", bytes_transferred: " << bytes_transferred
                         << ", bytes_required: " << buf_.size();
            OnFailure();
          } else {
            Packet::Header header =
                *reinterpret_cast<Packet::Header *>(buf_.data());
            buf_.resize(header.size);
            asio::async_read(socket_, asio::buffer(buf_),
                             asio::transfer_exactly(buf_.size()),
                             [this, header, self = this->shared_from_this()](
                                 const asio::error_code &error,
                                 std::size_t bytes_transferred) {
                               if (error || bytes_transferred != buf_.size()) {
                                 LOG(WARNING)
                                     << "recv error: " << error.message();
                                 OnFailure();
                               } else {
                                 OnPacket(header, buf_.data());
                               }
                             });
          }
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
    case Packet::PacketType::RUNDONE:
      OnRunDone(header.size, buffer);
      break;
    default:
      LOG(WARNING) << "undefined packet, type: " << header.type;
      break;
    }
  }

  void OnFailure(std::function<void(Pointer)> func) {
    failure_callback_ = std::move(func);
  }
  void OnConnect(std::function<void(Pointer)> func) {
    conn_callback_ = std::move(func);
  }
  void OnAskRun(std::function<void(Pointer)> func) {
    askrun_callback_ = std::move(func);
  }
  void OnRunDone(std::function<void(Pointer)> func) {
    rundone_callback_ = std::move(func);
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

    SetName(std::string(packet->identity, packet->size));
    if (conn_callback_) {
      conn_callback_(this->shared_from_this());
    }

    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
    Packet::make_response(buf_.size(), buf_.data(), Packet::PacketType::CONNECT,
                          0);
    asio::async_write(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            LOG(WARNING) << "connect exception";
            OnFailure();
          } else {
            Start();
          }
        });
  }
  void OnAskRun(std::size_t packet_size, void *buf) {
    if (askrun_callback_) {
      askrun_callback_(this->shared_from_this());
    }
  }
  void OnRunDone(std::size_t packet_size, void *buf) {
    if (rundone_callback_) {
      rundone_callback_(this->shared_from_this());
    }

    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
    Packet::make_response(buf_.size(), buf_.data(), Packet::PacketType::RUNDONE,
                          0);
    asio::async_write(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            LOG(WARNING) << "connect exception";
            OnFailure();
          } else {
            Start();
          }
        });
  }
  void OnDisconnect(std::size_t packet_size, void *packet) {
    if (disconn_callback_) {
      disconn_callback_(this->shared_from_this());
    }

    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
    Packet::make_response(buf_.size(), buf_.data(),
                          Packet::PacketType::DISCONNECT, 0);
    asio::async_write(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            LOG(WARNING) << "disconnect exception";
          }
        });
  }

  void ReplyRun() {
    buf_.resize(sizeof(Packet::Header) + sizeof(Packet::Response));
    Packet::make_response(buf_.size(), buf_.data(), Packet::ASKRUN, 0);

    asio::async_write(
        socket_, asio::buffer(buf_), asio::transfer_exactly(buf_.size()),
        [this, self = this->shared_from_this()](const asio::error_code &ec,
                                                std::size_t bytes_transferred) {
          if (ec || bytes_transferred != buf_.size()) {
            LOG(WARNING) << "reply exception";
            OnFailure();
          } else {
            Start();
          }
        });
  }

  static Pointer Create(asio::io_context &ctx, typename Protocol::socket peer) {
    return Pointer(new ClientProxy(ctx, std::move(peer)));
  }
};

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;

  asio::io_context ctx_;
  Protocol::acceptor acceptor_;

  const AppConfig &app_cfg_;
  Scheduler scheduler_;
  bool shutdown_{false};

public:
  SchedulerServer(const AppConfig &cfg)
      : acceptor_(ctx_, "/tmp/scheduler.sock"), app_cfg_(cfg),
        scheduler_(app_cfg_) {
    Start();
  }

  void Start() {
    if (!shutdown_) {
      acceptor_.async_accept(ctx_, [this](const asio::error_code &error,
                                          Protocol::socket peer) {
        if (error) {
          LOG(WARNING) << "accept error: " << error.message();
        } else {
          auto client = ClientProxy<Protocol>::Create(ctx_, std::move(peer));
          client->OnFailure(
              [this](std::shared_ptr<ClientProxy<Protocol>> client) {
                HandleFailure(client);
              });
          client->OnConnect(
              [this](std::shared_ptr<ClientProxy<Protocol>> client) {
                HandleConnect(std::move(client));
              });
          client->OnAskRun(
              [this](std::shared_ptr<ClientProxy<Protocol>> client) {
                HandleAskRun(std::move(client));
              });
          client->OnRunDone(
              [this](std::shared_ptr<ClientProxy<Protocol>> client) {
                HandleRunDone(std::move(client));
              });
          client->OnDisconnect(
              [this](std::shared_ptr<ClientProxy<Protocol>> client) {
                HandleDisconnect(std::move(client));
              });
          client->Start();
        }
        Start();
      });
    }
  }

  void HandleFailure(std::shared_ptr<ClientProxy<Protocol>> client) {
    // TODO
  }

  void HandleConnect(std::shared_ptr<ClientProxy<Protocol>> client) {
    // TODO
  }

  void HandleAskRun(std::shared_ptr<ClientProxy<Protocol>> client) {
    // TODO mark client ready in Scheduler, maybe ReplyRun immediately
    client->ReplyRun();
  }

  void HandleRunDone(std::shared_ptr<ClientProxy<Protocol>> client) {
    // TODO mark client done in Scheduler, get clients for running
    // client->ReplyRun();
  }

  void HandleDisconnect(std::shared_ptr<ClientProxy<Protocol>> client) {
    // TODO
  }

  void Shutdown() { shutdown_ = true; }
  void Run() {
    std::vector<Process> sub_processes;
    auto &&nodes = app_cfg_.Nodes();
    std::transform(nodes.begin(), nodes.end(),
                   std::back_inserter(sub_processes), [this](auto &&node) {
                     return Process::Create(
                         "gsched_loader", "--name", node.Name(), "--library",
                         node.Library(), "--scheduler", "/tmp/scheduler.sock");
                   });
    // TODO: fix client disconnect failed issue
    while (ctx_.run_for(std::chrono::seconds(1)) || !shutdown_) {
    }
    LOG(INFO) << "SchedulerServer shutdown success";
  }
};

} // namespace gsched
