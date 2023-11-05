#pragma once
#include <pthread.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "gsched/gsched.h"

inline std::vector<gsched::StringView<char>> Split(gsched::StringView<char> str,
                                                   char deli) {
  std::vector<gsched::StringView<char>> result;
  if (str.empty()) {
    return result;
  }

  const char *prev = str.begin();
  const char *cur = str.begin();
  while (cur != str.end()) {
    if (*cur == deli) {
      result.emplace_back(prev, cur);
      prev = cur + 1;
    }
    cur++;
  }
  result.emplace_back(prev, cur);
  return result;
}

// format: 1,2,4-6
// means: 1,2,4,5,6
inline int DoBind(const std::string &cpus) {
  cpu_set_t cpuset;
  CPU_ZERO(&cpuset);
  for (auto &&item : Split(cpus, ',')) {
    if (!item.empty()) {
      auto &&bg = Split(item, '-');
      if (bg.size() == 1) {
        CPU_SET(std::stoi(bg[0].to_string()), &cpuset);
      } else if (bg.size() == 2) {
        for (int beg = std::stoi(bg[0].to_string()),
                 end = std::stoi(bg[1].to_string());
             beg <= end; beg++) {
          CPU_SET(beg, &cpuset);
        }
      } else {
        return 1;
      }
    }
  }
  return pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset);
}

inline int DoExec(char *const argv[]) {
  if (!argv[0]) {
    return 1;
  }
  return execvp(argv[0], argv);
}
