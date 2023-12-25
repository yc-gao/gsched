#pragma once

#include <linux/getcpu.h>

#include <sstream>
#include <string>

namespace gsched {

template <typename T> std::string StrJoin(const std::string &deli, T &&strs) {
  std::stringstream ss;
  auto beg = strs.begin();
  auto end = strs.end();
  if (beg == end) {
    return ss.str();
  }
  ss << *beg;
  while (++beg != end) {
    ss << deli;
    ss << *beg;
  }
  return ss.str();
}

inline int CoreId() {
  unsigned int n;
  if (!getcpu(&n, NULL, NULL)) {
    return n;
  }
  return -1;
}

} // namespace gsched
