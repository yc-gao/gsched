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
    cb();
  }
  void Stop() { running_ = false; }
  void Sync(std::function<void()> cb) { cb(); }

  com::Slice Prepare(const std::string &channel, std::size_t size) {
    return {};
  }
  void Commit(const std::string &channel, com::Slice slice) {}
  com::Slice Fetch(const std::string &channel, bool consume) { return {}; }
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
