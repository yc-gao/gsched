#ifndef NDEBUG
#include <dlfcn.h>
#include <execinfo.h>

#include <iostream>

namespace {
void DumpStack() {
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
}

} // namespace
extern "C" void *__cxa_allocate_exception(std::size_t thrown_size) noexcept {
  static void *(*func)(std::size_t) =
      (void *(*)(std::size_t))dlsym(RTLD_NEXT, "__cxa_allocate_exception");
  DumpStack();
  return func(thrown_size);
}

#endif
