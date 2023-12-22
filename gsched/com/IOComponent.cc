#include "IOComponent.h"

#include <set>
#include <unordered_map>

#include "boost/asio/local/stream_protocol.hpp"
#include "boost/system/error_code.hpp"

#include "ChannelBuffer.h"
#include "ComponentEndpoint.h"

namespace gsched {

class IOComponent::ComImpl {
  using Protocol = boost::asio::local::stream_protocol;

  boost::asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  boost::asio::steady_timer timer_;

  NodeConfig node_cfg_;
  std::vector<ConnConfig> conns_cfg_;

  std::vector<std::string> inodes_;

  std::unordered_map<
      std::string, std::set<std::shared_ptr<com::ComponentEndpoint<Protocol>>>>
      channel2endpoints_;
  std::unordered_map<std::string,
                     std::shared_ptr<com::ComponentEndpoint<Protocol>>>
      node2endpoint_;
  std::unordered_map<std::string, com::ChannelBuffer> channel2buffer_;

  bool running_{true};

public:
  ComImpl(boost::asio::io_context &ctx, NodeConfig node_cfg,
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
  void Stop() {
    running_ = false;
    acceptor_.cancel();
    for (auto &item : node2endpoint_) {
      item.second->Close();
    }
    node2endpoint_.clear();
  }
  void Sync(std::function<void()> cb) { cb(); }

  void DoAccept() {
    acceptor_.async_accept([this](const boost::system::error_code &ec,
                                  typename Protocol::socket peer) {
      if (ec == boost::asio::error::operation_aborted) {
        return;
      }
      GSCHED_CHECK(!ec) << "accept error: " << ec.message();
      auto endpoint = com::ComponentEndpoint<Protocol>::Create(std::move(peer));
      endpoint->OnConnect(
          [this, endpoint = endpoint.get()](const std::string &channel) {
            channel2endpoints_[channel].insert(endpoint->shared_from_this());
            endpoint->OnDisconnect([this, endpoint]() {
              endpoint->Close();
              // TODO: earse endpoints
            });
          });

      endpoint->StartRecv();
    });
  }
  void DoConnect(std::function<void()> cb, int idx = 0, int c = 0) {
    if (idx >= inodes_.size()) {
      cb();
      return;
    }
    GSCHED_CHECK(c <= 10) << "connect timeout";
    auto endpoint =
        com::ComponentEndpoint<Protocol>::Create(Protocol::socket(ctx_));
    endpoint->Socket().async_connect(
        std::string(GSCHED_PREFIX) + "/" + inodes_[idx] + ".sock",
        [this, cb = std::move(cb), idx, c,
         endpoint](const boost::system::error_code &ec) {
          if (!ec) {
            for (auto &conn : conns_cfg_) {
              if (conn.dst.count(node_cfg_.node) && conn.src == inodes_[idx]) {
                endpoint->Connect(conn.channel);
              }
            }
            endpoint->OnPrepare(
                [this](const std::string &channel, std::size_t size) {
                  return channel2buffer_.at(channel).Prepare(size);
                });
            endpoint->OnCommit([this](const std::string &channel, Slice slice) {
              auto &buffer = channel2buffer_.at(channel);
              buffer.clear();
              return buffer.Commit(std::move(slice));
            });
            endpoint->StartRecv();
            node2endpoint_.emplace(inodes_[idx], std::move(endpoint));
            DoConnect(std::move(cb), idx + 1);
          } else {
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait([this, cb = std::move(cb), idx,
                               c](const boost::system::error_code &ec) {
              GSCHED_CHECK(!ec) << "timer wait error: " << ec.message();
              DoConnect(std::move(cb), idx, c + 1);
            });
          }
        });
  }

  Slice Prepare(const std::string &channel, std::size_t size) {
    return channel2buffer_[channel].Prepare(size);
  }
  void Commit(const std::string &channel, Slice slice) {
    auto &buffer = channel2buffer_.at(channel);
    buffer.Commit(std::move(slice));
    slice = buffer.Data();
    for (auto &item : channel2endpoints_) {
      for (auto &endpoint : item.second) {
        endpoint->SendData(channel, slice);
      }
    }
  }

  Slice Fetch(const std::string &channel, bool consume) {
    return channel2buffer_.at(channel).Data(consume);
  }
};

IOComponent::IOComponent() = default;
IOComponent::~IOComponent() = default;

void IOComponent::Init(boost::asio::io_context &ctx, NodeConfig node_cfg,
                       std::vector<ConnConfig> conns_cfg,
                       std::function<void()> cb) {
  impl_ = std::make_unique<IOComponent::ComImpl>(
      ctx, std::move(node_cfg), std::move(conns_cfg), std::move(cb));
}
void IOComponent::Stop() { impl_->Stop(); }
void IOComponent::Sync(std::function<void()> cb) { impl_->Sync(std::move(cb)); }

Slice IOComponent::Prepare(const std::string &channel, std::size_t size) {
  return impl_->Prepare(channel, size);
}
void IOComponent::Commit(const std::string &channel, Slice slice) {
  impl_->Commit(std::move(channel), std::move(slice));
}

Slice IOComponent::Fetch(const std::string &channel, bool consume) {
  return impl_->Fetch(std::move(channel), consume);
}

} // namespace gsched
