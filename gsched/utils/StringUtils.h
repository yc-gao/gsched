#pragma once

#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace gsched {
namespace util {

template <typename T>
std::string StringJoin(const std::string &delm, T &&items) {
  std::stringstream ss;
  auto beg = items.begin(), end = items.end();
  if (beg == end) {
    return ss.str();
  }
  ss << *beg++;
  while (beg != end) {
    ss << delm << *beg++;
  }
  return ss.str();
}

std::vector<std::string> StringSplit(const std::string &str,
                                     const std::regex &ws_re) {
  std::vector<std::string> tokens;
  std::copy(std::sregex_token_iterator(str.begin(), str.end(), ws_re, -1),
            std::sregex_token_iterator(), std::back_inserter(tokens));
  return tokens;
}

} // namespace util
} // namespace gsched
