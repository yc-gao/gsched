#pragma once

#include <unordered_map>
#include <vector>

#include "boost/asio/io_context.hpp"
#include "boost/asio/local/stream_protocol.hpp"
#include "boost/asio/steady_timer.hpp"

#include "AppConfig.h"
#include "com/MessageLoop.h"
#include "common.h"
#include "logging.h"

namespace gsched {

template <typename Protocol>
class SchedulerChannel
    : public MessageLoop<Protocol, SchedulerChannel<Protocol>> {
  using base_type = MessageLoop<Protocol, SchedulerChannel<Protocol>>;

  struct Packet {
    enum Type { NONE, OK, CONNECT, ASKRUN };
    Type type;
    union {
      char data[128];
      char node[128];
    };
  };

  using base_type::base_type;

public:
  using base_type::OnMessage;
  template <typename F> void OnConnect(F &&cb) {
    OnMessage([cb = std::forward<F>(cb)](const void *data, std::size_t size) {
      const Packet *packet = reinterpret_cast<const Packet *>(data);
      if (packet->type == Packet::CONNECT) {
        cb(std::string(packet->node));
        return true;
      }
      return false;
    });
  }
  template <typename F> void OnAskRun(F &&cb) {
    OnMessage([cb = std::forward<F>(cb)](const void *data, std::size_t size) {
      const Packet *packet = reinterpret_cast<const Packet *>(data);
      if (packet->type == Packet::ASKRUN) {
        cb();
        return true;
      }
      return false;
    });
  }
  template <typename F> void OnOk(F &&cb) {
    OnMessage([cb = std::forward<F>(cb)](const void *data, std::size_t size) {
      const Packet *packet = reinterpret_cast<const Packet *>(data);
      if (packet->type == Packet::OK) {
        cb();
        return true;
      }
      return false;
    });
  }

  using base_type::SendRaw;
  void SendConnect(const std::string &node) {
    GSCHED_CHECK(node.size() <= sizeof(Packet::node) - 1)
        << "node size overflow";
    Packet packet;
    packet.type = Packet::CONNECT;
    std::memcpy(packet.node, node.data(), node.size());
    SendRaw(&packet, sizeof(packet));
  }
  void SendAskRun() {
    Packet packet{Packet::ASKRUN};
    SendRaw(&packet, sizeof(packet));
  }
  void SendOk() {
    Packet packet{Packet::OK};
    SendRaw(&packet, sizeof(packet));
  }
};

class SchedulerPolicy {
  boost::asio::io_context &ctx_;
  AppConfig cfg_;

  std::function<void(const std::string &)> run_cb_;
  std::function<void(const std::string &)> stop_cb_;

public:
  SchedulerPolicy(boost::asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)) {}

  template <typename F> void OnRun(F &&f) { run_cb_ = std::forward<F>(f); }
  template <typename F> void OnStop(F &&f) { stop_cb_ = std::forward<F>(f); }

  void AskRun(const std::string &node) { run_cb_(node); }
  void Stop() {
    for (auto &node : cfg_.nodes) {
      stop_cb_(node.node);
    }
  }
};

class Scheduler {
  using Protocol = boost::asio::local::stream_protocol;
  using Channel = SchedulerChannel<Protocol>;

  boost::asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  AppConfig cfg_;
  SchedulerPolicy policy_;

  std::unordered_map<std::string, std::shared_ptr<Channel>> node2channel_;

public:
  Scheduler(boost::asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH), cfg_(std::move(cfg)),
        policy_(ctx_, cfg_) {
    policy_.OnRun(
        [this](const std::string &node) { node2channel_.at(node)->SendOk(); });
    policy_.OnStop([this](const std::string &node) {
      auto channel = node2channel_.at(node);
      channel->Close();
      channel->OnDisconnect([this, channel = channel.get(), node]() {
        channel->OnMessage();
        node2channel_.erase(node);
      });
    });
    DoAccept();
  }
  void DoAccept(int c = 0) {
    if (c >= cfg_.nodes.size()) {
      return;
    }
    acceptor_.async_accept([this, c](const boost::system::error_code &ec,
                                     typename Protocol::socket peer) {
      GSCHED_CHECK(!ec) << "scheduler accept error: " << ec.message();

      auto channel = Channel::Create(std::move(peer));
      channel->OnConnect([this, channel = channel.get()](std::string node) {
        HandleConnect(std::move(node), channel);
      });

      channel->StartRecv();
      DoAccept(c + 1);
    });
  }

  void HandleConnect(std::string node, Channel *channel) {
    GSCHED_CHECK(!node2channel_.count(node));
    channel->OnMessage();
    channel->OnAskRun([this, channel, node]() { policy_.AskRun(node); });

    node2channel_.emplace(std::move(node), channel->shared_from_this());
    if (node2channel_.size() == cfg_.nodes.size()) {
      for (auto &item : node2channel_) {
        item.second->SendOk();
      }
    }
  }

  void Stop() { policy_.Stop(); }
};

class SchedulerClient {
  using Protocol = boost::asio::local::stream_protocol;
  using Channel = SchedulerChannel<Protocol>;

  boost::asio::io_context &ctx_;
  boost::asio::steady_timer timer_;

  NodeConfig node_cfg_;
  std::vector<ConnConfig> conns_cfg_;

public:
  SchedulerClient(boost::asio::io_context &ctx, NodeConfig node_cfg,
                  std::vector<ConnConfig> conns_cfg)
      : ctx_(ctx), timer_(ctx_), node_cfg_(std::move(node_cfg)),
        conns_cfg_(std::move(conns_cfg)) {
    DoConnect();
  }
  void DoConnect(int c = 0) {
    GSCHED_CHECK(c <= 10) << node_cfg_.node << " connect to master timeout";
    auto channel = Channel::Create(Protocol::socket(ctx_));
    channel->Socket().async_connect(
        GSCHED_SERVER_PATH,
        [this, c, channel](const boost::system::error_code &ec) {
          if (!ec) {
            channel->SendConnect(node_cfg_.node);
            channel->OnOk(
                [this, channel = channel.get()]() { HandleConnect(channel); });
            channel->StartRecv();
          } else {
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait(
                [this, c, channel](const boost::system::error_code &ec) {
                  GSCHED_CHECK(!ec) << "timer wait error: " << ec.message();
                  DoConnect(c + 1);
                });
          }
        });
  }

  void HandleConnect(Channel *channel) {
    channel->OnMessage();
    channel->OnOk([this, channel]() { HandleRun(channel); });
    channel->OnDisconnect([channel]() {
      channel->OnMessage();
      channel->Close();
    });

    channel->SendAskRun();
  }
  void HandleRun(Channel *channel) {
    channel->SendAskRun();
    GSCHED_LOG(INFO) << node_cfg_.node << " run once";
  }
};

} // namespace gsched
