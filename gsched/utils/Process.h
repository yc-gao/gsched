#pragma once
#include <signal.h>

#include <algorithm>
#include <sched.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "gsched/logging.h"

namespace gsched {

class Process {
  pid_t pid_;

  void Exec(std::vector<std::string> args) {
    std::vector<const char *> tmp;
    std::transform(args.begin(), args.end(), std::back_inserter(tmp),
                   [](auto &t) { return t.c_str(); });
    tmp.push_back(0);

    GSCHED_CHECK(execvp(tmp[0], (char *const *)(tmp.data())));
  }

public:
  Process(std::vector<std::string> args) {
    pid_ = fork();
    GSCHED_CHECK(pid_ != -1);
    if (!pid_) {
      Exec(std::move(args));
    }
  }

  void Kill(int sig = SIGTERM) { GSCHED_CHECK(!kill(pid_, sig)); }

  void Join() { GSCHED_CHECK(waitpid(pid_, NULL, 0)); }

  template <typename... Args> static Process Create(Args &&...args) {
    return Process(std::vector<std::string>{std::forward<Args>(args)...});
  }
};

} // namespace gsched
