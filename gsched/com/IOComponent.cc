#include "IOComponent.h"

#include <unordered_map>

#include "ChannelBuffer.h"

namespace gsched {

class IOComponent::ComImpl {
  std::unordered_map<std::string, com::ChannelBuffer> channel2buffer_;

public:
  Slice Prepare(std::size_t size) { return {}; }
  void Commit(std::string channel, Slice slice) {}

  Slice Fetch(std::string channel, bool consume) { return {}; }
};

Slice IOComponent::Prepare(std::size_t size) { return impl_->Prepare(size); }
void IOComponent::Commit(std::string channel, Slice slice) {
  impl_->Commit(std::move(channel), std::move(slice));
}

Slice IOComponent::Fetch(std::string channel, bool consume) {
  return impl_->Fetch(std::move(channel), consume);
}

} // namespace gsched
