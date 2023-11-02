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
  using Pointer = std::shared_ptr<ClientProxy>;

  std::function<void(Pointer)> failure_cb_;
  std::function<void(Pointer)> fire_cb_;
  std::function<void(Pointer)> connect_cb_;
  std::function<void(Pointer)> askrun_cb_;
  std::function<void(Pointer)> disconnect_cb_;

  std::string identity_;

  ClientProxy(asio::io_context &ctx, typename Protocol::socket peer)
      : EventLoop<Protocol>(ctx, std::move(peer)) {}

public:
  void OnFailure(std::function<void(Pointer)> func) {
    failure_cb_ = std::move(func);
  }
  void OnFailure() override {
    if (failure_cb_) {
      failure_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::OnFailure();
  }
  void OnFire(std::function<void(Pointer)> func) { fire_cb_ = std::move(func); }
  void OnFire(std::size_t size, const void *buf) override {
    if (size < sizeof(Packet::FireRequest)) {
      LOG(WARNING) << "broken fire packet";
      OnFailure();
      return;
    }
    const Packet::FireRequest *req =
        reinterpret_cast<const Packet::FireRequest *>(buf);
    switch (req->type) {
    default:
      LOG(WARNING) << "undefined fire type";
      OnFailure();
      return;
      break;
    case Packet::FireType::IDENTITY:
      SetIdentity(std::string(req->identity, req->identity_size));
      break;
    }
    if (fire_cb_) {
      fire_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::OnFire(size, buf);
  }
  void OnConnect(std::function<void(Pointer)> func) {
    connect_cb_ = std::move(func);
  }
  void OnConnect(std::size_t size, const void *buf) override {
    if (connect_cb_) {
      connect_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::SendConnect(
        EventLoop<Protocol>::Buffer(),
        [this]() { EventLoop<Protocol>::MainLoop(); },
        [this]() { OnFailure(); });
  }
  void OnAskRun(std::function<void(Pointer)> func) {
    askrun_cb_ = std::move(func);
  }
  void OnAskRun(std::size_t size, const void *buf) override {
    if (askrun_cb_) {
      askrun_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::OnAskRun(size, buf);
  }
  void OnDisconnect(std::function<void(Pointer)> func) {
    disconnect_cb_ = std::move(func);
  }
  void OnDisconnect(std::size_t size, const void *buf) override {
    if (disconnect_cb_) {
      disconnect_cb_(this->shared_from_this());
    }
    EventLoop<Protocol>::OnDisconnect(size, buf);
  }

  void Start() { EventLoop<Protocol>::MainLoop(); }

  const std::string &GetIdentity() const { return identity_; }
  void SetIdentity(std::string identity) { identity_ = std::move(identity); }

  std::shared_ptr<EventLoop<Protocol>> RefSelf() override {
    return this->shared_from_this();
  }
  static std::shared_ptr<ClientProxy> Create(asio::io_context &ctx,
                                             typename Protocol::socket peer) {
    return std::shared_ptr<ClientProxy>(new ClientProxy(ctx, std::move(peer)));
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
    client->SendAskRun([]() {},
                       []() { LOG(WARNING) << "send askrun packet failed"; });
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
