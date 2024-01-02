#pragma once

#include <sys/syscall.h>
#include <unistd.h>

#include <chrono>
#include <cstdint>
#include <iomanip>

#include <ostream>
#include <sstream>
#include <string>

namespace gsched {

inline std::uint64_t CurrentTimeStamp() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

inline void DumpMem(std::ostream &os, const void *data, std::size_t size) {
  std::size_t idx = 0;
  while (idx < size) {
    os << std::hex << std::setw(16) << std::setfill('0')
       << reinterpret_cast<const void *>(reinterpret_cast<const char *>(data) +
                                         idx);
    for (int i = 0; i < 16 && idx < size; i++, idx++) {
      os << " " << std::hex << std::setw(2) << std::setfill('0')
         << (0xff & (int)reinterpret_cast<const char *>(data)[idx]);
    }
    os << '\n';
  }
}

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
