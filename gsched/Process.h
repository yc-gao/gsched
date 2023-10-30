#pragma once
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstddef>
#include <string>
#include <utility>

#include "logging.h"

namespace gsched {

class Process {
  pid_t pid_;

public:
  Process(const Process &) = delete;
  Process &operator=(const Process &) = delete;

  Process(Process &&other) : pid_(std::exchange(other.pid_, -1)) {}
  Process &operator=(Process &&other) {
    pid_ = std::exchange(other.pid_, -1);
    return *this;
  }

  Process() : pid_(-1) {}

  Process(const char *name, const char *args[]) {
    pid_ = fork();
    if (pid_ == 0) {
      execvp(args[0], const_cast<char *const *>(args));
      CHECK(0) << "execvp " << name << "failed";
    }
  }

  int Kill() { return kill(pid_, SIGKILL); }
  int Term() { return kill(pid_, SIGTERM); }
  void Wait() { waitpid(pid_, nullptr, 0); }

  bool Good() const { return pid_ != -1; }

  template <typename... Args> static Process Create(Args &&...args);
};

namespace {

inline void SetupArg(const char *args[], const char *arg) { args[0] = arg; }

inline void SetupArg(const char *args[], const std::string &arg) {
  SetupArg(args, arg.data());
}

inline void SetupArgs(const char *args[]) { SetupArg(args, nullptr); }

template <typename T, typename... Args>
void SetupArgs(const char *args[], T &&arg, Args &&...extra) {
  SetupArg(args, std::forward<T>(arg));
  SetupArgs(args + 1, std::forward<Args>(extra)...);
}

} // namespace

template <typename... Args> Process Process::Create(Args &&...args) {
  static_assert(sizeof...(args) > 0, "please set cmd");
  const char *buf[sizeof...(args) + 1];
  SetupArgs(buf, std::forward<Args>(args)...);
  return Process(buf[0], buf);
}

} // namespace gsched
