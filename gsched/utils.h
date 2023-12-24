#pragma once

#include <sched.h>

namespace gsched {

inline int CoreId() {
  unsigned int n;
  if (!getcpu(&n, NULL)) {
    return n;
  }
  return -1;
}

} // namespace gsched
