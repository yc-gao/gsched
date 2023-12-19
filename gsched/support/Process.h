#pragma once
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "logging.h"

namespace gsched {

class Process {
  pid_t pid_{0};

public:
  Process() = default;
  Process(Process &&other) : pid_(std::exchange(other.pid_, 0)) {}
  Process(const Process &) = delete;
  Process &operator=(Process other) {
    pid_ = std::exchange(other.pid_, 0);
    return *this;
  }

  Process(const char *file, char *const argv[]) {
    pid_ = fork();
    if (pid_ == 0) {
      execvp(file, argv);
      GSCHED_LOG(FATAL) << "execvp failed";
    }
  };

  int kill(int sig = SIGTERM) { return ::kill(pid_, sig); }

  void join() { ::waitpid(pid_, nullptr, 0); }
  bool good() const { return pid_; }

  static Process Create(const std::string &file,
                        const std::vector<std::string> &args) {
    std::vector<const char *> c_args;
    std::transform(args.begin(), args.end(), std::back_inserter(c_args),
                   [](auto &&arg) { return arg.c_str(); });
    c_args.push_back(nullptr);
    return Process(file.c_str(), (char *const *)(c_args.data()));
  }

  static Process Create(const std::vector<std::string> &args) {
    return Create(args[0], args);
  }
};

} // namespace gsched
