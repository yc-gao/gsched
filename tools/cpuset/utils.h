#pragma once
#include <pthread.h>
#include <unistd.h>

#include <string>
#include <vector>

class StringView {
  const char *beg_;
  const char *end_;

public:
  StringView(const char *beg, const char *end) : beg_(beg), end_(end) {}
  StringView(const std::string &str)
      : StringView(str.data(), str.data() + str.size()) {}

  std::string Str() { return {beg_, end_}; }
  std::size_t size() { return end_ - beg_; }
  bool empty() { return size() == 0; }

  char operator[](std::size_t pos) { return beg_[pos]; }

  const char *begin() { return beg_; }
  const char *end() { return end_; }

  StringView Sub(std::size_t idx) { return {beg_ + idx, end_}; }
  StringView Sub(std::size_t idx, std::size_t size) {
    return {beg_ + idx, beg_ + idx + size};
  }
};

inline std::vector<StringView> Split(StringView str, char deli) {
  std::vector<StringView> result;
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

inline int DoBind(const std::string &cpus) {
  cpu_set_t cpuset;
  CPU_ZERO(&cpuset);
  for (auto &&item : Split(cpus, ',')) {
    if (!item.empty()) {
      auto &&bg = Split(item, '-');
      if (bg.size() == 1) {
        CPU_SET(std::stoi(bg[0].Str()), &cpuset);
      } else if (bg.size() == 2) {
        for (int beg = std::stoi(bg[0].Str()), end = std::stoi(bg[1].Str());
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
