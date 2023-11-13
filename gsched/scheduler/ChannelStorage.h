#pragma once

#include <vector>

#include <gsl/span>

namespace gsched {

class ChannelBuffer {
  using buffer_type = std::vector<char>;

  buffer_type fbuf_;
  buffer_type bbuf_;

public:
  void Flip() {
    using std::swap;
    swap(fbuf_, bbuf_);
  }

  gsl::span<char> front() { return fbuf_; }
  gsl::span<char> front(std::size_t size) {
    fbuf_.resize(size);
    return front();
  }
  void front(buffer_type &buf) {
    using std::swap;
    swap(fbuf_, buf);
  }

  gsl::span<char> back() { return bbuf_; }
  gsl::span<char> back(std::size_t size) {
    bbuf_.resize(size);
    return back();
  }
  void back(buffer_type &buf) {
    using std::swap;
    swap(bbuf_, buf);
  }
};

class ChannelStorage {
  std::unordered_map<std::string, ChannelBuffer> bufs_;

public:
  ChannelBuffer &buffer(const std::string &channel) { return bufs_[channel]; }
};

} // namespace gsched
