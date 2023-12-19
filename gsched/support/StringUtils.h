#pragma once
#include <sstream>
#include <string>

namespace gsched {

namespace StringUtils {

template <typename C>
std::string Join(const C &elems, const std::string &delim) {
  std::stringstream buf;
  if (elems.empty()) {
    return buf.str();
  }
  auto first = elems.begin();
  auto last = elems.end();
  buf << *first;
  while (first != last) {
    buf << delim << *first++;
  }
  return buf.str();
}

} // namespace StringUtils
} // namespace gsched
