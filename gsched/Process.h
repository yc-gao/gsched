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

  static Process Create(const char *name, const char *args[]) {
    return Process(name, args);
  }

  static Process Create(const std::string &name,
                        const std::vector<std::string> &tmp) {
    std::vector<const char *> args;
    std::transform(tmp.begin(), tmp.end(), std::back_inserter(args),
                   [](auto &&item) { return item.c_str(); });
    args.push_back(nullptr);
    return Create(name.c_str(), args.data());
  }
};

} // namespace gsched
