#include "IOComponent.h"

#include <set>
#include <unordered_map>

#include "asio/local/stream_protocol.hpp"
#include "boost/system/error_code.hpp"

#include "ChannelBuffer.h"
#include "ComponentEndpoint.h"

namespace gsched {

class IOComponent::ComImpl {
  using Protocol = asio::local::stream_protocol;
  using Endpoint = com::ComponentEndpoint<Protocol>;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  asio::steady_timer timer_;

  NodeConfig node_cfg_;
  std::vector<ConnConfig> conns_cfg_;

  std::vector<std::string> inodes_;

  std::unordered_map<std::string,
                     std::shared_ptr<com::ComponentEndpoint<Protocol>>>
      node2endpoint_;
  std::unordered_map<
      std::string, std::set<std::shared_ptr<com::ComponentEndpoint<Protocol>>>>
      channel2endpoints_;
  std::unordered_map<std::string, com::ChannelBuffer> channel2buffer_;

  bool running_{true};

public:
  ComImpl(asio::io_context &ctx, NodeConfig node_cfg,
          std::vector<ConnConfig> conns_cfg, std::function<void()> cb)
      : ctx_(ctx), acceptor_(ctx_, std::string(GSCHED_PREFIX) + "/" +
                                       node_cfg.node + ".sock"),
        timer_(ctx_), node_cfg_(std::move(node_cfg)),
        conns_cfg_(std::move(conns_cfg)) {
    std::set<std::string> inodes;
    for (auto &conn : conns_cfg_) {
      if (conn.dst.count(node_cfg_.node)) {
        inodes.insert(conn.src);
      }
    }
    std::move(inodes.begin(), inodes.end(), std::back_inserter(inodes_));
    DoAccept();
    DoConnect(std::move(cb));
  }
  void DoAccept() {
    acceptor_.async_accept([this](const asio::error_code &ec,
                                  typename Protocol::socket peer) {
      if (ec == asio::error::operation_aborted) {
        return;
      }
      GSCHED_CHECK(!ec) << "accept error: " << ec.message();
      auto endpoint = Endpoint::Create(std::move(peer));
      endpoint->OnDisconnect([this, endpoint = endpoint.get()]() {
        auto tmp = endpoint->shared_from_this();
        for (auto &item : channel2endpoints_) {
          item.second.erase(tmp);
        }
        endpoint->Close();
      });
      endpoint->OnConnect(
          [this, endpoint = endpoint.get()](const std::string &channel) {
            channel2endpoints_[channel].insert(endpoint->shared_from_this());
          });
      endpoint->StartRecv();
      DoAccept();
    });
  }
  void DoConnect(std::function<void()> cb, int idx = 0, int c = 0) {
    if (idx >= inodes_.size()) {
      Sync(std::move(cb));
      return;
    }
    GSCHED_CHECK(c <= 100) << "connect timeout";
    auto endpoint = Endpoint::Create(Protocol::socket(ctx_));
    endpoint->Socket().async_connect(
        std::string(GSCHED_PREFIX) + "/" + inodes_[idx] + ".sock",
        [this, cb = std::move(cb), idx, c,
         endpoint](const asio::error_code &ec) {
          if (!ec) {
            endpoint->OnPrepare(
                [this](const std::string &channel, std::size_t size) {
                  return channel2buffer_[channel].Prepare(size);
                });
            endpoint->OnCommit(
                [this](const std::string &channel, com::Slice slice) {
                  auto &buffer = channel2buffer_[channel];
                  buffer.clear();
                  buffer.Commit(std::move(slice));
                });
            for (auto &conn : conns_cfg_) {
              if (conn.src == inodes_[idx] && conn.dst.count(node_cfg_.node)) {
                endpoint->SendConnect(conn.channel);
              }
            }
            endpoint->StartRecv();
            node2endpoint_.emplace(inodes_[idx], endpoint);
            DoConnect(std::move(cb), idx + 1);
          } else {
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait(
                [this, cb = std::move(cb), idx, c](const asio::error_code &ec) {
                  GSCHED_CHECK(!ec) << "timer wait error: " << ec.message();
                  DoConnect(std::move(cb), idx, c + 1);
                });
          }
        });
  }

  void Stop() {
    running_ = false;
    acceptor_.cancel();
    for (auto &node : inodes_) {
      auto endpoint = node2endpoint_.at(node);
      endpoint->OnDisconnect([] {});
      endpoint->Close();
    }
  }
  void DoSync(std::function<void()> cb, int idx = 0) {
    if (idx >= inodes_.size()) {
      cb();
      return;
    }
    node2endpoint_.at(inodes_[idx])
        ->Sync([this, cb = std::move(cb), idx]() mutable {
          DoSync(std::move(cb), idx + 1);
        });
  }
  void Sync(std::function<void()> cb) { DoSync(std::move(cb)); }

  com::Slice Prepare(const std::string &channel, std::size_t size) {
    return channel2buffer_[channel].Prepare(size);
  }
  void Commit(const std::string &channel, com::Slice slice) {
    auto iter = channel2endpoints_.find(channel);
    if (iter != channel2endpoints_.end()) {
      auto &buffer = channel2buffer_[channel];
      buffer.Commit(std::move(slice));
      auto tmp = buffer.Data(true);
      for (auto &endpoint : iter->second) {
        endpoint->SendData(channel, tmp);
      }

    } else {
      GSCHED_WARNING << node_cfg_.node << " commit " << channel
                     << " failed, no node sub";
    }
  }
  com::Slice Fetch(const std::string &channel, bool consume) {
    return channel2buffer_[channel].Data(consume);
  }
};

IOComponent::IOComponent() = default;
IOComponent::~IOComponent() = default;

void IOComponent::Init(asio::io_context &ctx, NodeConfig node_cfg,
                       std::vector<ConnConfig> conns_cfg,
                       std::function<void()> cb) {
  node_cfg_ = node_cfg;
  conns_cfg_ = conns_cfg;
  impl_ = std::make_unique<IOComponent::ComImpl>(
      ctx, std::move(node_cfg), std::move(conns_cfg), std::move(cb));
}
void IOComponent::Stop() { impl_->Stop(); }
void IOComponent::Sync(std::function<void()> cb) { impl_->Sync(std::move(cb)); }

com::Slice IOComponent::Prepare(const std::string &channel, std::size_t size) {
  return impl_->Prepare(channel, size);
}
void IOComponent::Commit(const std::string &channel, com::Slice slice) {
  impl_->Commit(std::move(channel), std::move(slice));
}

com::Slice IOComponent::Fetch(const std::string &channel, bool consume) {
  return impl_->Fetch(std::move(channel), consume);
}

} // namespace gsched
