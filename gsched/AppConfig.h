#pragma once
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

namespace gsched {

class AppConfig {
  nlohmann::json cfg_;

public:
  AppConfig() = default;
  AppConfig(nlohmann::json cfg) : cfg_(std::move(cfg)) {}

  bool CheckValid() const { return true; }

  static AppConfig FromJson(const std::string &fname) {
    std::ifstream fs(fname);
    return AppConfig(nlohmann::json::parse(fs));
  }
};

} // namespace gsched
