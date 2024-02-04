#pragma once

#include <sstream>
#include <string>

namespace gsched {
namespace util {

template <typename T>
std::string StringJoin(const std::string &delm, T &&items) {
  std::stringstream ss;
  auto beg = items.begin(), end = items.end();
  if (beg == end) {
    return ss.str();
  }
  ss << *beg++;
  while (beg != end) {
    ss << delm << *beg++;
  }
  return ss.str();
}

} // namespace util
} // namespace gsched
