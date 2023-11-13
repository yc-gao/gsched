#pragma once
#include <unordered_map>
#include <vector>

#include <gsl/span>

namespace gsched {

class ChannelBuffer {
  std::vector<char> fg_;
  std::vector<char> bg_;

  std::size_t bg_counter_{0};

public:
  void Flip() { std::swap(fg_, bg_); }

  auto &&front() { return fg_; }
  std::vector<char> front(std::vector<char> buf) {
    using std::swap;
    swap(fg_, buf);
    return std::move(buf);
  }
  auto &&back() { return bg_; }
  std::vector<char> back(std::vector<char> buf) {
    using std::swap;
    swap(bg_, buf);
    return std::move(buf);
  }

  std::size_t back_ref() { return ++bg_counter_; }
  std::size_t back_unref() { return --bg_counter_; }
  std::size_t back_count() { return bg_counter_; }

  gsl::span<char> buffer(std::size_t size = -1) {
    if (size >= 0) {
      front().resize(size);
    }
    return front();
  }
};

class ChannelStorage {
  std::unordered_map<std::string, ChannelBuffer> channel2buffer_;

public:
  ChannelBuffer *channel(const std::string &channel) {
    return &channel2buffer_[channel];
  }
};

} // namespace gsched
