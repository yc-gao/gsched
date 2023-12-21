#pragma once

#include <unordered_map>
#include <vector>

#include "boost/asio/io_context.hpp"
#include "boost/asio/local/stream_protocol.hpp"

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
    enum Type { NONE, CONNECT };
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

  void SendConnect(const std::string &node) {
    GSCHED_CHECK(node.size() <= sizeof(Packet::node) - 1)
        << "node size overflow";
    Packet packet;
    packet.type = Packet::CONNECT;
    std::memcpy(packet.node, node.data(), node.size());
    SendRaw(&packet, sizeof(packet));
  }
};

class SchedulerPolicy {
  boost::asio::io_context &ctx_;
  AppConfig cfg_;

public:
  SchedulerPolicy(boost::asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)) {}

  void Stop() {}
};

class Scheduler {
  using Protocol = boost::asio::local::stream_protocol;

  boost::asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  AppConfig cfg_;
  SchedulerPolicy policy_;

  std::unordered_map<std::string, std::shared_ptr<SchedulerChannel<Protocol>>>
      node2channel_;

public:
  Scheduler(boost::asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH), cfg_(std::move(cfg)),
        policy_(ctx_, cfg_) {
    DoAccept();
  }
  void DoAccept(int c = 0) {
    if (c >= cfg_.nodes.size()) {
      return;
    }
    acceptor_.async_accept([this, c](const boost::system::error_code &ec,
                                     typename Protocol::socket peer) {
      GSCHED_CHECK(!ec) << "scheduler accept error: " << ec.message();

      auto channel = SchedulerChannel<Protocol>::Create(std::move(peer));

      channel->OnConnect([this, channel = channel.get()](std::string node) {
        HandleConnect(std::move(node), channel);
      });
      channel->StartRecv();
      DoAccept(c + 1);
    });
  }

  void HandleConnect(std::string node, SchedulerChannel<Protocol> *channel) {
    GSCHED_CHECK(!node2channel_.count(node));
    node2channel_.emplace(std::move(node), channel->shared_from_this());
  }

  void Stop() { policy_.Stop(); }
};

class SchedulerClient {
  using Protocol = boost::asio::local::stream_protocol;

  boost::asio::io_context &ctx_;

  NodeConfig node_cfg_;
  std::vector<ConnConfig> conns_cfg_;

public:
  SchedulerClient(boost::asio::io_context &ctx, NodeConfig node_cfg,
                  std::vector<ConnConfig> conns_cfg)
      : ctx_(ctx), node_cfg_(std::move(node_cfg)),
        conns_cfg_(std::move(conns_cfg)) {}
};

} // namespace gsched
