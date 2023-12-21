#pragma once

#include <memory>

#include "gsched/common.h"

namespace gsched {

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

} // namespace gsched
