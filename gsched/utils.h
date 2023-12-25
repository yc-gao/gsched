#pragma once

#include <sys/syscall.h>
#include <unistd.h>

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

inline int getcpu(unsigned *cpu, unsigned *node, struct getcpu_cache *tcache) {
  int ret;
  ret = syscall(__NR_getcpu, cpu, node, tcache);
  return ret;
}

inline int CoreId() {
  unsigned int n;
  if (!getcpu(&n, NULL, NULL)) {
    return n;
  }
  return -1;
}

} // namespace gsched
