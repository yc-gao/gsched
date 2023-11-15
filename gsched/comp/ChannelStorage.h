#pragma once
#include <iostream>
#include <unordered_map>
#include <vector>

namespace gsched {

class ChannelBuffer {
  using buffer_type = std::vector<char>;

  buffer_type fg_;
  buffer_type bg_;

public:
  buffer_type &front() { return fg_; }
  buffer_type &front(std::size_t size) {
    fg_.resize(size);
    return fg_;
  }
  void front(buffer_type &buf) {
    using std::swap;
    swap(buf, fg_);
  }
  void clear() { fg_.resize(0); }
};

class ChannelStorage {
  std::unordered_map<std::string, ChannelBuffer> channel2buffer_;

public:
  ChannelBuffer &Buffer(const std::string &channel) {
    return channel2buffer_[channel];
  }
};

} // namespace gsched
