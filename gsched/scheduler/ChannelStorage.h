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

  void clear() { fg_.clear(); }

  gsl::span<char> front(std::size_t size = 0) {
    if (size) {
      fg_.resize(size);
    }
    return fg_;
  }
  gsl::span<char> back(std::size_t size = 0) {
    if (size) {
      bg_.resize(size);
    }
    return bg_;
  }

  gsl::span<char> back_ref(std::size_t size = 0) {
    ++bg_counter_;
    return back(size);
  }
  bool back_unref() {
    if (!--bg_counter_) {
      Flip();
      return true;
    }
    return false;
  }
};

class ChannelStorage {
  std::unordered_map<std::string, ChannelBuffer> channel2buffer_;

public:
  auto clear(const std::string &channel) {
    return channel2buffer_[channel].clear();
  }
  auto front(const std::string &channel, std::size_t size = 0) {
    return channel2buffer_[channel].front(size);
  }
  auto back_ref(const std::string &channel, std::size_t size = 0) {
    return channel2buffer_[channel].back_ref(size);
  }
  auto back_unref(const std::string &channel) {
    return channel2buffer_[channel].back_unref();
  }
};

} // namespace gsched
