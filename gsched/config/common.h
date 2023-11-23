#pragma once
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

namespace gsched {

template <typename C> struct Config {
  static C FromString(const std::string &str) {
    return nlohmann::json::parse(str);
  }
  static C FromFile(const std::string &fname) {
    std::ifstream fs(fname);
    return nlohmann::json::parse(fs);
  }
  template <typename... Args> std::string Dump(Args &&...args) const {
    nlohmann::json j = *static_cast<const C *>(this);
    return j.dump(std::forward<Args>(args)...);
  }
};

} // namespace gsched
