#pragma once
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include <asio.hpp>

#include "AsyncIO.h"
#include "Scheduler.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Process.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

template <typename Protocol>
class ClientProxy : public SchedulerProxy<Protocol, ClientProxy<Protocol>>,
                    public std::enable_shared_from_this<ClientProxy<Protocol>> {
  using self_type = ClientProxy<Protocol>;
  using proxy_type = SchedulerProxy<Protocol, self_type>;
  using pointer_type = std::shared_ptr<self_type>;

  asio::io_context &ctx_;
  typename Protocol::socket socket_;

  std::string identity_;

  ClientProxy(asio::io_context &ctx, typename Protocol::socket peer)
      : ctx_(ctx), socket_(std::move(peer)), proxy_type(socket_) {}

public:
  void Start() {
    this->OnDisconnect([this]() { this->SendDisconnect(); });
    this->OnConnect([this]() { this->SendConnect(); });
    this->OnIdentity(
        [this](std::string identity) { SetIdentity(std::move(identity)); });

    this->RecvLoop();
  }

  const std::string GetIdentity() const { return identity_; }
  void SetIdentity(std::string identity) { identity_ = std::move(identity); }

  pointer_type RefSelf() override { return this->shared_from_this(); }
  static pointer_type Create(asio::io_context &ctx,
                             typename Protocol::socket peer) {
    return pointer_type(new self_type(ctx, std::move(peer)));
  }
};

class SchedulerServer {
  using Protocol = asio::local::stream_protocol;

  asio::io_context ctx_;
  Protocol::acceptor acceptor_;

  const AppConfig &app_cfg_;
  Scheduler scheduler_;

  std::unordered_map<std::string, std::weak_ptr<ClientProxy<Protocol>>>
      clients_;

public:
  SchedulerServer(const AppConfig &cfg)
      : acceptor_(ctx_, GSOCK_PREFIX "/scheduler.sock"), app_cfg_(cfg),
        scheduler_(app_cfg_) {}

  void Start() {
    acceptor_.async_accept(ctx_, [this](const asio::error_code &error,
                                        typename Protocol::socket peer) {
      if (error == asio::error::operation_aborted) {
        return;
      }

      if (error) {
        LOG(FATAL) << "accept error, msg: " << error.message();
      } else {
        auto client = ClientProxy<Protocol>::Create(ctx_, std::move(peer));
        client->OnConnect([this, client = client.get()]() {
          HandleConnect(std::move(client));
        });
        client->OnAskRun([this, client = client.get()]() {
          HandleAskRun(std::move(client));
        });
        client->OnDisconnect([this, client = client.get()]() {
          HandleDisconnect(std::move(client));
        });
        client->Start();
      }
      Start();
    });
  }

  void HandleDisconnect(ClientProxy<Protocol> *client) {
    LOG(INFO) << "node " << client->GetIdentity() << " disconnected";
    clients_.erase(client->GetIdentity());
  }
  void HandleConnect(ClientProxy<Protocol> *client) {
    LOG(INFO) << "node " << client->GetIdentity() << " connected";
    clients_.emplace(client->GetIdentity(), client->RefSelf());
  }

  void HandleAskRun(ClientProxy<Protocol> *client) {
    scheduler_.EnqueueAskRun(client->GetIdentity());
    while (auto next = scheduler_.GetNextRunnable()) {
      auto &&item = *next;
      if (item.first.count() == 0) {
        auto client = clients_[item.second].lock();
        if (client) {
          client->SendAskRun();
        } else {
          // TODO: deal with issue
        }
      } else {
        // TODO: run after duration
      }
    }
  }

  void Shutdown() { acceptor_.cancel(); }

  void Run() {
    Start();

    // std::vector<Process> sub_processes;
    // std::transform(app_cfg_.nodes.begin(), app_cfg_.nodes.end(),
    //                std::back_inserter(sub_processes), [this](auto &&node) {
    //                  // TODO: optim later
    //                  std::vector<std::string> args{
    //                      "gsched_loader",
    //                      "--identity",
    //                      node.first,
    //                      "--library",
    //                      node.second.library,
    //                      "--scheduler",
    //                      GSOCK_PREFIX "/scheduler.sock",
    //                      "--params",
    //                      DumpConfig(node.second.parameters),
    //                      "--connections",
    //                      DumpConfig(app_cfg_.connections)};
    //                  LOG(INFO) << "create process using: ";
    //                  for (auto &&item : args) {
    //                    LOG(INFO) << "        " << item;
    //                  }
    //                  return Process::Create(args[0], args);
    //                });
    ctx_.run();
  }
};

} // namespace gsched
