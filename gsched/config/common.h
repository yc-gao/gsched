#pragma once
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

namespace gsched {

template <typename C> struct Config {
  template <typename T>
  static auto Get(const nlohmann::json &j, const std::string &key, T &&val) {
    if (j.contains(key)) {
      return Get<std::remove_cv_t<std::remove_reference_t<T>>>(j, key);
    } else {
      return val;
    }
  }
  template <typename T>
  static T Get(const nlohmann::json j, const std::string &key) {
    return j.at(key).template get<T>();
  }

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
