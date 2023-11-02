#pragma once
#include <stdexcept>
#include <string>

namespace gsched {

template <typename CharT, typename Traits = std::char_traits<CharT>>
class StringView {
  using size_type = std::size_t;
  using value_type = CharT;
  using pointer = CharT *;
  using const_pointer = const CharT *;
  using reference = CharT &;
  using const_reference = const CharT &;

  static constexpr size_type npos = size_type(-1);

  const_pointer beg_;
  size_type len_;

public:
  StringView(const_pointer beg, size_type len) : beg_(beg), len_(len) {}
  StringView(const_pointer beg, const_pointer end)
      : StringView(beg, std::distance(beg, end)) {}

  StringView(const std::string &str) : StringView(str.data(), str.length()) {}
  StringView(const_pointer str) : StringView(str, Traits::length(str)) {}

  auto to_string() const {
    return std::basic_string<CharT, Traits>(beg_, len_);
  }

  void swap(StringView &other) {
    std::swap(beg_, other.beg_);
    std::swap(len_, other.len_);
  }

  size_type size() const { return len_; }
  size_type length() const { return len_; }
  bool empty() const { return length() == 0; }

  const_reference operator[](size_type pos) const { return beg_[pos]; }
  const_reference front() const { return beg_[0]; }
  const_reference back() const { return beg_[len_ - 1]; }
  const_pointer data() const { return beg_; }

  const_pointer begin() const { return beg_; }
  const_pointer end() const { return beg_ + len_; }

  StringView substr(size_type pos, size_type n = npos) const {
    if (pos > len_) {
      throw std::out_of_range("StringView::substr");
    }
    return StringView(beg_ + pos, std::min(size() - pos, n));
  }
};

} // namespace gsched
