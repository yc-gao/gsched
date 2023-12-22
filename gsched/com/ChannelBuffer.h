#pragma once

#include <algorithm>
#include <deque>
#include <set>
#include <vector>

#include "gsched/com/Slice.h"

namespace gsched {
namespace com {

class ChannelBuffer {
  class ChunkImpl : public Chunk {
    static constexpr std::size_t alignment = 4096;
    std::vector<char> buf_;
    std::size_t size_{0};

  public:
    void resize(std::size_t size) {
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
  struct ChunkCompare {
    bool operator()(const std::shared_ptr<ChunkImpl> &lhs,
                    const std::shared_ptr<ChunkImpl> &rhs) const {
      return lhs->capacity() < rhs->capacity();
    }
  };

  std::set<std::shared_ptr<ChunkImpl>, ChunkCompare> chunks_;
  std::deque<std::shared_ptr<ChunkImpl>> commited_;

public:
  std::size_t size() const { return commited_.size(); }
  bool empty() const { return !size(); }

  Slice Prepare(std::size_t size, bool commit = false) {
    std::shared_ptr<ChunkImpl> chunk;
    auto iter = std::lower_bound(
        chunks_.begin(), chunks_.end(), size,
        [](const std::shared_ptr<ChunkImpl> &chunk, std::size_t size) {
          return chunk->capacity() < size;
        });
    if (iter != chunks_.end()) {
      chunk = *iter;
    } else {
      chunk = std::make_shared<ChunkImpl>();
      chunks_.emplace(chunk);
    }
    chunk->resize(size);
    if (commit) {
      chunk = std::shared_ptr<ChunkImpl>(
          chunk.get(), [this, chunk = std::move(chunk)](void *) mutable {
            chunks_.erase(chunk);
            commited_.emplace_back(std::move(chunk));
          });
    }
    return {chunk};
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
