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

  std::function<void(Pointer)> failure_callback_;
  std::function<void(Pointer)> conn_callback_;
  std::function<void(Pointer)> askrun_callback_;
  std::function<void(Pointer)> disconn_callback_;

  std::vector<std::size_t> buf_;
  std::string identity_;

  template <typename C, typename F1, typename F2>
  void SendPacket(C &&c, F1 &&resolve, F2 &&reject) {
    SendPacket(c.size(), c.data(), std::forward<F1>(resolve),
               std::forward<F2>(reject));
  }
  template <typename F1, typename F2>
  void SendPacket(std::size_t size, const void *buf, F1 &&resolve,
                  F2 &&reject) {
    asio::async_write(
        socket_, asio::buffer(buf, size), asio::transfer_exactly(size),
        [this, self = this->shared_from_this(), size,
         resolve = std::forward<F1>(resolve),
         reject = std::forward<F2>(reject)](const asio::error_code &error,
                                            std::size_t bytes_transferred) {
          if (error || bytes_transferred != size) {
            LOG(WARNING) << "send packet error, msg: " << error.message();
            reject();
          } else {
            resolve();
          }
        });
  }

  template <typename C, typename F1, typename F2>
  void RecvPacket(C &c, F1 &&resolve, F2 &&reject) {
    c.resize(sizeof(Packet::Header));
    asio::async_read(
        socket_, asio::buffer(c), asio::transfer_exactly(c.size()),
        [this, self = this->shared_from_this(), &c,
         resolve = std::forward<F1>(resolve),
         reject = std::forward<F2>(reject)](const asio::error_code &error,
                                            std::size_t bytes_transferred) {
          if (error || bytes_transferred != c.size()) {
            LOG(WARNING) << "recv header error, msg: " << error.message();
            reject();
          } else {
            Packet::Header header =
                *reinterpret_cast<Packet::Header *>(c.data());
            c.resize(header.size);
            asio::async_read(
                socket_, asio::buffer(c), asio::transfer_exactly(c.size()),
                [this, self = this->shared_from_this(), header, &c,
                 resolve = std::move(resolve),
                 reject = std::move(reject)](const asio::error_code &error,
                                             std::size_t bytes_transferred) {
                  if (error || bytes_transferred != buf_.size()) {
                    LOG(WARNING) << "recv body error, msg: " << error.message();
                    reject();
                  } else {
                    resolve(header, c.data());
                  }
                });
          }
        });
  }

public:
  ClientProxy(asio::io_context &ctx, typename Protocol::socket peer)
      : ctx_(ctx), socket_(std::move(peer)) {}

  const std::string &GetIdentity() const { return identity_; }
  void SetIdentity(std::string identity) { identity_ = std::move(identity); }

  void Start() { EventLoop(); }

  void EventLoop() {
    RecvPacket(
        buf_,
        [this](const Packet::Header &header, void *buffer) {
          DispatchPacket(header, buffer);
        },
        [this]() { OnFailure(); });
  }

  void DispatchPacket(const Packet::Header &header, void *buffer) {
    switch (header.type) {
    case Packet::PacketType::CONNECT:
      OnConnect(header.size, buffer);
      break;
    case Packet::PacketType::FIRE:
      OnFire(header.size, buffer);
      break;
    case Packet::PacketType::ASKRUN:
      OnAskRun(header.size, buffer);
      break;
    case Packet::PacketType::DISCONNECT:
      OnDisconnect(header.size, buffer);
      break;
    default:
      LOG(WARNING) << "undefined packet, type: " << header.type;
      OnFailure();
      break;
    }
  }

  void OnFailure(std::function<void(Pointer)> func) {
    failure_callback_ = std::move(func);
  }
  void OnFailure() {
    if (failure_callback_) {
      failure_callback_(this->shared_from_this());
    }
  }

  void OnConnect(std::function<void(Pointer)> func) {
    conn_callback_ = std::move(func);
  }
  void OnConnect(std::size_t packet_size, void *buf) {
    if (conn_callback_) {
      conn_callback_(this->shared_from_this());
    }
    Packet::make_connect(buf_);
    SendPacket(
        buf_, [this]() { EventLoop(); },
        [this]() {
          LOG(WARNING) << "send connect packet failed";
          OnFailure();
        });
  }

  void OnFire(std::size_t packet_size, void *buf) {
    if (packet_size < sizeof(Packet::FireRequest)) {
      LOG(WARNING) << "broken fire packet";
      OnFailure();
    } else {
      Packet::FireRequest *req = reinterpret_cast<Packet::FireRequest *>(buf);
      switch (req->type) {
      case Packet::FireType::NAME:
        SetIdentity(std::string(req->identity, req->identity_size));
        EventLoop();
        break;
      default:
        LOG(WARNING) << "undefined fire type: " << req->type;
        OnFailure();
        break;
      }
    }
  }

  void OnAskRun(std::function<void(Pointer)> func) {
    askrun_callback_ = std::move(func);
  }
  void OnAskRun(std::size_t packet_size, void *packet) {
    if (askrun_callback_) {
      askrun_callback_(this->shared_from_this());
    }
    EventLoop();
  }

  void OnDisconnect(std::function<void(Pointer)> func) {
    disconn_callback_ = std::move(func);
  }
  void OnDisconnect(std::size_t packet_size, void *packet) {
    Packet::make_disconnect(buf_);
    SendPacket(
        buf_,
        [this]() {
          if (disconn_callback_) {
            disconn_callback_(this->shared_from_this());
          }
        },
        [this]() {
          LOG(WARNING) << "send disconnect packet failed";
          if (disconn_callback_) {
            disconn_callback_(this->shared_from_this());
          }
        });
  }

  void SendAskRun() {
    std::size_t size = sizeof(Packet::Header) + sizeof(Packet::AskRunRequest);
    std::shared_ptr<char[]> buf(new char[size]);
    Packet::make_askrun(size, buf.get());

    SendPacket(
        size, buf.get(), [buf]() {},
        []() { LOG(WARNING) << "send askrun packet failed"; });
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
    LOG(WARNING) << "client " << client->GetIdentity()
                 << " disconnect on failure";
  }

  void HandleConnect(std::shared_ptr<ClientProxy<Protocol>> client) {
    LOG(INFO) << "client " << client->GetIdentity() << " connect";
  }

  void HandleAskRun(std::shared_ptr<ClientProxy<Protocol>> client) {
    // TODO
    client->SendAskRun();
  }

  void HandleDisconnect(std::shared_ptr<ClientProxy<Protocol>> client) {
    LOG(INFO) << "client " << client->GetIdentity() << " disconnect";
  }

  void Shutdown() { shutdown_ = true; }

  void Run() {
    std::vector<Process> sub_processes;
    auto &&nodes = app_cfg_.Nodes();
    std::transform(nodes.begin(), nodes.end(),
                   std::back_inserter(sub_processes), [this](auto &&node) {
                     return Process::Create("gsched_loader", "--identity",
                                            node.Name(), "--library",
                                            node.Library(), "--scheduler",
                                            "/tmp/scheduler.sock");
                   });
    // TODO: fix client disconnect failed issue
    ctx_.run();
    LOG(INFO) << "SchedulerServer shutdown success";
  }
};

} // namespace gsched
