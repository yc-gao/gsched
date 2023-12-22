#include "IOComponent.h"

#include <unordered_map>

#include "ChannelBuffer.h"

namespace gsched {

class IOComponent::ComImpl {

  boost::asio::io_context &ctx_;

  NodeConfig node_cfg_;
  std::vector<ConnConfig> conns_cfg_;

  std::unordered_map<std::string, com::ChannelBuffer> channel2buffer_;

  bool running_{true};

public:
  ComImpl(boost::asio::io_context &ctx, NodeConfig node_cfg,
          std::vector<ConnConfig> conns_cfg, std::function<void()> cb)
      : ctx_(ctx), node_cfg_(std::move(node_cfg)),
        conns_cfg_(std::move(conns_cfg)) {
    cb();
  }
  void Stop() { running_ = false; }
  void Sync(std::function<void()> cb) { cb(); }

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
