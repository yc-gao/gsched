#pragma once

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

public:
  Slice Prepare(std::size_t size) { return {}; }
  void Commit(Slice slice) {}

  Slice Data(bool consume = true) { return {}; }
};

} // namespace com
} // namespace gsched
