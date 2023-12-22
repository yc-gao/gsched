#include "IOComponent.h"

#include <set>
#include <unordered_map>

#include "boost/asio/local/stream_protocol.hpp"
#include "boost/system/error_code.hpp"

#include "ChannelBuffer.h"

namespace gsched {

class IOComponent::ComImpl {
  using Protocol = boost::asio::local::stream_protocol;

  boost::asio::io_context &ctx_;
  Protocol::acceptor acceptor_;
  boost::asio::steady_timer timer_;

  NodeConfig node_cfg_;
  std::vector<ConnConfig> conns_cfg_;

  std::vector<std::string> inodes_;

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
  }
  void Sync(std::function<void()> cb) { cb(); }

  void DoAccept() {
    acceptor_.async_accept([](const boost::system::error_code &ec,
                              typename Protocol::socket peer) {
      if (ec == boost::asio::error::operation_aborted) {
        return;
      }
      GSCHED_CHECK(!ec) << "component accept error: " << ec.message();
    });
  }
  void DoConnect(std::function<void()> cb) { cb(); }

  Slice Prepare(std::size_t size) { return {}; }
  void Commit(std::string channel, Slice slice) {}

  Slice Fetch(std::string channel, bool consume) { return {}; }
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

Slice IOComponent::Prepare(std::size_t size) { return impl_->Prepare(size); }
void IOComponent::Commit(std::string channel, Slice slice) {
  impl_->Commit(std::move(channel), std::move(slice));
}

Slice IOComponent::Fetch(std::string channel, bool consume) {
  return impl_->Fetch(std::move(channel), consume);
}

} // namespace gsched
