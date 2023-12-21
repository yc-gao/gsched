#pragma once

#include <deque>
#include <set>
#include <vector>

#include "gsched/com/Slice.h"

namespace gsched {
namespace com {

class ChannelBuffer {
  class ChunkImpl : public Chunk {
    std::vector<char> buf_;
    std::size_t size_{0};

  public:
    void resize(std::size_t size) {
      // TODO: alignment
      constexpr std::size_t alignment = 4096;
      if (size > buf_.size()) {
        buf_.resize((size + alignment - 1) / alignment * alignment);
      }
      size_ = size;
    }
    std::size_t capacity() const { return buf_.size(); }

    const void *data() const { return const_cast<ChunkImpl *>(this)->data(); }
    void *data() { return buf_.data(); }
    std::size_t size() const { return size_; }
  };

  std::set<std::shared_ptr<ChunkImpl>> chunks_;
  std::deque<std::shared_ptr<ChunkImpl>> commited_;

public:
  Slice Prepare(std::size_t size) {
    // TODO:
    return {};
  }
  void Commit(Slice slice) {
    auto chunk = std::dynamic_pointer_cast<ChunkImpl>(slice.chunk());
    chunks_.erase(chunk);
    commited_.emplace_back(std::move(chunk));
  }

  Slice Data(bool consume = true) {
    if (commited_.empty()) {
      return {};
    }
    auto chunk = commited_.front();
    if (consume) {
      commited_.pop_front();
      chunk = std::shared_ptr<ChunkImpl>(
          chunk.get(), [this, chunk = std::move(chunk)](void *) mutable {
            chunks_.insert(std::move(chunk));
          });
    }
    return {chunk};
  }
};

} // namespace com
} // namespace gsched
