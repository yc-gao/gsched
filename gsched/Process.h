#pragma once
#include <algorithm>
#include <sys/wait.h>
#include <unistd.h>

#include <string>
#include <utility>
#include <vector>

#include "logging.h"

namespace gsched {

class Process {
  pid_t pid_;

public:
  Process(Process &&other) : pid_(std::exchange(other.pid_, -1)) {}
  Process(const Process &) = delete;
  Process &operator=(Process other) {
    pid_ = std::exchange(other.pid_, -1);
    return *this;
  }

  Process(const char *file, char *const argv[]) {
    pid_ = fork();
    if (pid_ == 0) {
      execvp(file, argv);
      GSCHED_LOG(FATAL) << "Process execvp failed";
    }
  };

  void join() { waitpid(pid_, nullptr, 0); }
  bool good() const { return pid_ != -1; }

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
