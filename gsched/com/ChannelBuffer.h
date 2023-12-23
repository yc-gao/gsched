#pragma once

#include <algorithm>
#include <deque>
#include <memory>
#include <set>
#include <vector>

#include "gsched/common.h"

namespace gsched {
namespace com {

struct Chunk {
  virtual void *data() = 0;
  virtual const void *data() const = 0;
  virtual std::size_t size() const = 0;
};

class Slice {
  std::shared_ptr<Chunk> chunk_;
  std::size_t start_;
  std::size_t size_;

public:
  DECLARE_COPY_MOVE(Slice)

  Slice() : Slice(nullptr, 0, 0) {}
  Slice(std::shared_ptr<Chunk> chunk) : Slice(chunk, 0, chunk->size()) {}
  Slice(std::shared_ptr<Chunk> chunk, std::size_t start, std::size_t size)
      : chunk_(std::move(chunk)), start_(start), size_(size) {}

  std::shared_ptr<Chunk> chunk() { return chunk_; }

  void *data() { return reinterpret_cast<char *>(chunk_->data()) + start_; }
  const void *data() const {
    return reinterpret_cast<const char *>(chunk_->data()) + start_;
  }

  std::size_t size() const { return size_; }

  bool empty() const { return !size(); }
  operator bool() const { return size(); }
};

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

  void clear() {
    std::move(commited_.begin(), commited_.end(),
              std::inserter(chunks_, chunks_.end()));
    commited_.clear();
  }

  Slice Prepare(std::size_t size) {
    std::shared_ptr<ChunkImpl> chunk;
    auto iter = std::lower_bound(
        chunks_.begin(), chunks_.end(), size,
        [](const std::shared_ptr<ChunkImpl> &chunk, std::size_t size) {
          return chunk->capacity() < size;
        });
    if (iter != chunks_.end()) {
      chunk = *iter;
      chunks_.erase(iter);
    } else {
      chunk = std::make_shared<ChunkImpl>();
    }
    chunk->resize(size);
    return {chunk};
  }
  void Commit(Slice slice) {
    auto chunk = std::dynamic_pointer_cast<ChunkImpl>(slice.chunk());
    commited_.emplace_back(std::move(chunk));
  }

  Slice Data(bool consume = true) {
    if (commited_.empty()) {
      return {};
    }
    auto chunk = commited_.front();
    // TODO: check later
    if (consume) {
      commited_.pop_front();
      chunk = std::shared_ptr<ChunkImpl>(chunk.get(),
                                         [this, chunk = chunk](void *) mutable {
                                           chunks_.insert(std::move(chunk));
                                         });
    }
    return {chunk};
  }
};

} // namespace com
} // namespace gsched
