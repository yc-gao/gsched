#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <memory>
#include <set>
#include <vector>

#include "gsched/logging.h"

namespace gsched {
namespace comm_detail {

struct Chunk {
  using value_type = std::uint8_t;
  using size_type = std::size_t;

  using pointer = value_type *;
  using const_pointer = const value_type *;

  virtual pointer data() = 0;
};

class Slice {
  using value_type = std::uint8_t;
  using size_type = std::size_t;

  using pointer = value_type *;
  using const_pointer = const value_type *;

  using iterator = pointer;
  using const_iterator = const_pointer;

  std::shared_ptr<Chunk> chunk_;
  size_type start_;
  size_type size_;

public:
  Slice(std::shared_ptr<Chunk> chunk, size_type start, size_type size)
      : chunk_(std::move(chunk)), start_(start), size_(size) {}

  pointer data() { return chunk_->data() + start_; }
  const const_pointer data() const { return const_cast<Slice *>(this)->data(); }

  size_type size() const { return size_; }
  operator bool() const { return !empty(); }
  bool empty() const { return !size(); }

  iterator begin() { return data(); }
  iterator end() { return begin() + size(); }
  const_pointer begin() const { return data(); }
  const_pointer end() const { return begin() + size(); }

  std::shared_ptr<Chunk> chunk() { return chunk_; }
  const std::shared_ptr<Chunk> chunk() const { return chunk_; }
};

class Buffer {
  constexpr static std::size_t alignment = 4096;

  class ChunkImpl : public Chunk {
    std::vector<value_type> buf_;
    size_type size_;

  public:
    size_type capacity() const { return buf_.size(); }
    size_type size() const { return size_; }
    pointer data() { return buf_.data(); }

    void resize(size_type size) {
      if (size > buf_.size()) {
        buf_.resize((size + alignment - 1) / alignment * alignment);
      }
      size_ = size;
    }
  };

  struct ChunkCompare {
    bool operator()(const std::shared_ptr<ChunkImpl> &lhs,
                    const std::shared_ptr<ChunkImpl> &rhs) const {
      return lhs->capacity() < rhs->capacity();
    }
  };

  std::set<std::shared_ptr<ChunkImpl>, ChunkCompare> chunks_;
  std::deque<std::shared_ptr<ChunkImpl>> packs_;

public:
  std::size_t size() const { return packs_.size(); }
  bool empty() const { return !size(); }
  operator bool() const { return !empty(); }

  Slice prepare(std::size_t size) {
    auto iter = std::lower_bound(
        chunks_.begin(), chunks_.end(), size,
        [](const std::shared_ptr<ChunkImpl> &chunk, std::size_t size) {
          return chunk->capacity() < size;
        });
    if (iter == chunks_.end()) {
      auto chunk = std::make_shared<ChunkImpl>();
      chunk->resize(size);
      chunks_.emplace(chunk);
      return {std::move(chunk), 0, size};
    } else {
      auto chunk = *iter;
      chunk->resize(size);
      return {std::move(chunk), 0, size};
    }
  }
  void commit(Slice slice) {
    std::shared_ptr<ChunkImpl> chunk =
        std::dynamic_pointer_cast<ChunkImpl>(slice.chunk());
    chunks_.erase(chunk);
    packs_.push_back(std::move(chunk));
  }

  Slice data(bool consume = false) {
    if (packs_.empty()) {
      return {nullptr, 0, 0};
    }
    auto chunk = packs_.front();
    if (consume) {
      packs_.pop_front();
      chunk = std::shared_ptr<ChunkImpl>(chunk.get(), [this, chunk](void *) {
        chunks_.emplace(std::move(chunk));
      });
      return {chunk, 0, chunk->size()};
    } else {
      return {chunk, 0, chunk->size()};
    }
  }
  void consume(Slice slice) {
    std::shared_ptr<ChunkImpl> chunk =
        std::dynamic_pointer_cast<ChunkImpl>(slice.chunk());
    GSCHED_CHECK(chunk == packs_.front());
    packs_.pop_front();
    chunks_.emplace(std::move(chunk));
  }

  void write(const void *data, std::size_t size) {
    auto slice = prepare(size);
    std::memcpy(slice.data(), data, size);
    commit(std::move(slice));
  }
  template <typename T> void write(const T &val) { write(&val, sizeof(val)); }

  template <typename T> friend Buffer &operator<<(Buffer &buf, const T &val) {
    buf.write(val);
    return buf;
  }
};

} // namespace comm_detail
} // namespace gsched
