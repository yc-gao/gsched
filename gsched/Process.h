#pragma once
#include <unistd.h>

#include <cstddef>
#include <string>
#include <utility>

namespace gsched {
class Process {
  pid_t pid_;

public:
  Process(const char *fname, char const *argv[]) {
    pid_ = fork();
    if (pid_ == 0) {
      // TODO
    }
  }

  bool Good() const { return pid_ != -1; }

  template <typename... Args> static Process Create(Args &&...args);
};

inline void SetupArg(char const *argv[], const char *arg) { argv[0] = arg; }
inline void SetupArg(char const *argv[], const std::string &arg) {
  argv[0] = arg.c_str();
}

inline void SetupArgv(char *argv[]) { argv[0] = NULL; }

template <typename T, typename... Args>
void SetupArgv(char *argv[], T &&arg, Args &&...args) {
  SetupArg(argv, std::forward<T>(arg));
  SetupArgv(argv + 1, std::forward<Args>(args)...);
}

template <typename... Args> Process Process::Create(Args &&...args) {
  static_assert(sizeof...(args) > 0, "please set cmd");
  char const *argv[sizeof...(args) + 1];
  SetupArgv(argv, std::forward<Args>(args)...);
  return Process(argv[0], argv);
}

} // namespace gsched
