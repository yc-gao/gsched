#pragma once

#include <functional>

#include "gsched/common.h"

namespace gsched {

class Defer {
  std::function<void()> func_;

public:
  ~Defer() {
    if (func_) {
      func_();
    }
  }
  GSCHED_NOCOPY(Defer)
  GSCHED_NOMOVE(Defer)

  template <typename F> Defer(F &&f) : func_(std::forward<F>(f)) {}
};

} // namespace gsched

#define GSCHED_DEFER(expr)                                                     \
  gsched::Defer GSCHED_CAT(__gsched_defer_, __LINE__)([&]() { expr; });
