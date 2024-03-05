#include "gsched/gsched.h"

#include <dlfcn.h>
#include <execinfo.h>

#include <iostream>

#include "gsched/logging.h"

extern "C" void *__cxa_allocate_exception(std::size_t thrown_size) noexcept {
  static void *(*func)(std::size_t) =
      (void *(*)(std::size_t))dlsym(RTLD_NEXT, "__cxa_allocate_exception");
  int nptrs;
  void *buffer[200];
  char **strings;

  nptrs = backtrace(buffer, 200);
  strings = backtrace_symbols(buffer, nptrs);
  std::cerr << "dump backtrace:\n";
  if (NULL != strings) {
    for (int i = 0; i < nptrs; i++) {
      std::cerr << strings[i] << std::endl;
    }
    free(strings);
  }
  return func(thrown_size);
}

namespace gsched {

void Init(const char *argv0) { InitLogging(argv0); }

} // namespace gsched
