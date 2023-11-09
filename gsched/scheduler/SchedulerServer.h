#pragma once
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include <asio.hpp>

#include "EventLoop.h"
#include "Scheduler.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Process.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {
template <typename Protocol>
class ClientProxy : public ProxyBase<Protocol, ClientProxy<Protocol>>,
                    public std::enable_shared_from_this<ClientProxy<Protocol>> {
  using self_type = ClientProxy<Protocol>;
  using proxy_type = ProxyBase<Protocol, self_type>;
  using pointer_type = std::shared_ptr<self_type>;

  asio::io_context &ctx_;
  typename Protocol::socket socket_;

  std::string identity_;

  ClientProxy(asio::io_context &ctx, typename Protocol::socket peer)
      : ctx_(ctx), socket_(std::move(peer)), proxy_type(ctx, socket_) {

    proxy_type::OnConnect([this](std::size_t, const void *) {
      this->SendConnect();
      return true;
    });
    proxy_type::OnFire([this](std::size_t size, const void *buf) {
      if (size < sizeof(Packet::FirePacket)) {
        proxy_type::OnFailure(asio::error::basic_errors::broken_pipe);
        return false;
      } else {
        const Packet::FirePacket *packet =
            reinterpret_cast<const Packet::FirePacket *>(buf);
        switch (packet->type) {
        case Packet::FireType::IDENTITY:
          SetIdentity(std::string(packet->identity, packet->identity_size));
          return true;
          break;
        default:
          LOG(ERROR) << "OnFire callback: undefined fire type, type: "
                     << static_cast<int>(packet->type);
          proxy_type::OnFailure(asio::error::basic_errors::broken_pipe);
          return false;
          break;
        }
      }
    });
    proxy_type::OnDisconnect(
        [this](std::size_t, const void *) { this->SendDisconnect(); });

  }

public:
  void OnFailure(std::function<void(pointer_type)> func) {
    proxy_type::OnFailure([this, func = std::move(func)](
                              const asio::error_code &ec) { func(RefSelf()); });
  }
  void OnConnect(std::function<void(pointer_type)> func) {
    proxy_type::OnConnect(
        [this, func = std::move(func)](std::size_t, const void *) {
          func(RefSelf());
          return true;
        });
  }
  void OnDisconnect(std::function<void(pointer_type)> func) {
    proxy_type::OnDisconnect(
        [this, func = std::move(func)](std::size_t, const void *) {
          func(RefSelf());
        });
  }

  void OnRequest(std::function<void(pointer_type)> func) {
    proxy_type::OnRequest(
        [this, func = std::move(func)](std::size_t, const void *) {
          func(RefSelf());
          return true;
        });
  }

  void OnAskRun(std::function<void(pointer_type)> func) {
    proxy_type::OnRequest(
        [this, func = std::move(func)](std::size_t size, const void *buf) {
          const Packet::ReqPacket *packet =
              reinterpret_cast<const Packet::ReqPacket *>(buf);
          switch (packet->type) {
          case Packet::ReqType::ASKRUN:
            func(RefSelf());
            return true;
            break;
          default:
            LOG(ERROR) << "OnRequest callback: undefined req type, type: "
                       << static_cast<int>(packet->type);
            proxy_type::OnFailure(asio::error::basic_errors::broken_pipe);
            return false;
            break;
          }
        });
  }
  void SendAskRun() { this->SendReq(Packet::ReqPacket::make_askrun()); }

  void Start() { this->ReadLoop(); }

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
        LOG(ERROR) << "accept error, msg: " << error.message();
      } else {
        auto client = ClientProxy<Protocol>::Create(ctx_, std::move(peer));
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

  void HandleConnect(std::shared_ptr<ClientProxy<Protocol>> client) {
    LOG(INFO) << "node " << client->GetIdentity() << " connected";
    clients_.emplace(client->GetIdentity(), client);
  }

  void HandleAskRun(std::shared_ptr<ClientProxy<Protocol>> client) {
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

  void HandleDisconnect(std::shared_ptr<ClientProxy<Protocol>> client) {
    LOG(INFO) << "node " << client->GetIdentity() << " disconnected";
    clients_.erase(client->GetIdentity());
  }

  void Shutdown() { acceptor_.cancel(); }

  void Run() {
    Start();

    std::vector<Process> sub_processes;
    std::transform(app_cfg_.nodes.begin(), app_cfg_.nodes.end(),
                   std::back_inserter(sub_processes), [this](auto &&node) {
                     // TODO: optim later
                     std::vector<std::string> args{
                         "gsched_loader",
                         "--identity",
                         node.first,
                         "--library",
                         node.second.library,
                         "--scheduler",
                         GSOCK_PREFIX "/scheduler.sock",
                         "--params",
                         DumpConfig(node.second.parameters),
                         "--connections",
                         DumpConfig(app_cfg_.connections)};
                     LOG(INFO) << "create process using: ";
                     for (auto &&item : args) {
                       LOG(INFO) << "        " << item;
                     }
                     return Process::Create(args[0], args);
                   });
    ctx_.run();
  }
};

} // namespace gsched
