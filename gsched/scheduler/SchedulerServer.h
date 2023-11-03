#pragma once
#include <functional>
#include <memory>
#include <vector>

#include <asio.hpp>

#include "EventLoop.h"
#include "Scheduler.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Process.h"
#include "gsched/logging.h"

namespace gsched {
template <typename Protocol>
class ClientProxy : public EventLoop<Protocol>,
                    public std::enable_shared_from_this<ClientProxy<Protocol>> {

  using eventloop = EventLoop<Protocol>;
  using pointer = std::shared_ptr<ClientProxy>;

  std::array<std::function<void(pointer)>, Packet::PacketType::COUNT> cb_;

  std::string identity_;

  ClientProxy(asio::io_context &ctx, typename Protocol::socket peer)
      : eventloop(ctx, std::move(peer)) {}

public:
  void Start() { this->ReadLoop(); }

  void OnFailure(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::NONE] = std::move(func);
  }
  void OnFailure() {
    if (cb_[Packet::PacketType::NONE]) {
      cb_[Packet::PacketType::NONE](this->shared_from_this());
    }
    eventloop::OnFailure();
  }

  void OnFire(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::FIRE] = std::move(func);
  }
  void OnFire(std::size_t size, const void *buf) {
    if (size >= sizeof(Packet::FireRequest)) {
      const Packet::FireRequest *req =
          reinterpret_cast<const Packet::FireRequest *>(buf);
      switch (req->type) {
      case Packet::FireType::IDENTITY: {
        SetIdentity(std::string(req->identity, req->identity_size));
        if (cb_[Packet::PacketType::FIRE]) {
          cb_[Packet::PacketType::FIRE](this->shared_from_this());
        }
        eventloop::OnFire(size, buf);
      } break;
      default:
        OnFailure();
        break;
      }
    } else {
      OnFailure();
    }
  }

  void OnConnect(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::CONNECT] = std::move(func);
  }
  void OnConnect(std::size_t size, const void *buf) {
    if (cb_[Packet::PacketType::CONNECT]) {
      cb_[Packet::PacketType::CONNECT](this->shared_from_this());
    }
    this->SendConnect();
    eventloop::OnConnect(size, buf);
  }

  void OnAskRun(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::ASKRUN] = std::move(func);
  }
  void OnAskRun(std::size_t size, const void *buf) {
    if (cb_[Packet::PacketType::ASKRUN]) {
      cb_[Packet::PacketType::ASKRUN](this->shared_from_this());
    }
    eventloop::OnAskRun(size, buf);
  }

  void OnDisconnect(std::function<void(pointer)> func) {
    cb_[Packet::PacketType::DISCONNECT] = std::move(func);
  }
  void OnDisconnect(std::size_t size, const void *buf) {
    if (cb_[Packet::PacketType::DISCONNECT]) {
      cb_[Packet::PacketType::DISCONNECT](this->shared_from_this());
    }
    this->SendDisconnect();
    eventloop::OnDisconnect(size, buf);
  }

  const std::string GetIdentity() const { return identity_; }
  void SetIdentity(std::string identity) { identity_ = std::move(identity); }

  std::shared_ptr<eventloop> RefSelf() override {
    return this->shared_from_this();
  }
  static pointer Create(asio::io_context &ctx, typename Protocol::socket peer) {
    return pointer(new ClientProxy(ctx, std::move(peer)));
  }
};

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;

  asio::io_context ctx_;
  Protocol::acceptor acceptor_;

  const AppConfig &app_cfg_;
  Scheduler scheduler_;

public:
  SchedulerServer(const AppConfig &cfg)
      : acceptor_(ctx_, "/tmp/scheduler.sock"), app_cfg_(cfg),
        scheduler_(app_cfg_) {
    Start();
  }

  void Start() {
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
        client->OnAskRun([this](std::shared_ptr<ClientProxy<Protocol>> client) {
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

  void HandleFailure(std::shared_ptr<ClientProxy<Protocol>> client) {}
  void HandleConnect(std::shared_ptr<ClientProxy<Protocol>> client) {}
  void HandleAskRun(std::shared_ptr<ClientProxy<Protocol>> client) {
    // TODO: using scheduler
    client->SendAskRun();
  }
  void HandleDisconnect(std::shared_ptr<ClientProxy<Protocol>> client) {}

  void Shutdown() { acceptor_.cancel(); }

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
