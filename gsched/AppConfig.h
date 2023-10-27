#pragma once
#include <algorithm>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

namespace gsched {

class NodeConfig {
  std::string name_;
  const nlohmann::json &cfg_;

public:
  NodeConfig(std::string name, const nlohmann::json &cfg)
      : name_(std::move(name)), cfg_(cfg) {}

  const std::string &Name() const { return name_; }
};

class AppConfig {
  nlohmann::json cfg_;
  std::vector<NodeConfig> nodes_;

public:
  AppConfig() = default;
  AppConfig(nlohmann::json cfg) : cfg_(std::move(cfg)) {
    std::transform(cfg["nodes"].items().begin(), cfg["nodes"].items().end(),
                   std::back_inserter(nodes_), [](auto &&item) {
                     return NodeConfig(item.key(), item.value());
                   });
  }

  bool CheckValid() const { return true; }

  const std::vector<NodeConfig> &Nodes() const { return nodes_; }

  static AppConfig FromJson(const std::string &fname) {
    std::ifstream fs(fname);
    return AppConfig(nlohmann::json::parse(fs));
  }
};

} // namespace gsched
