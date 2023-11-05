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
  std::string Library() const { return cfg_["library"].get<std::string>(); }
  std::string Param(const std::string &key) const {
    return cfg_["parameters"][key].get<std::string>();
  }
  auto Params() const { return cfg_["parameters"].dump(); }

  void Dump(std::ostream &os) const {
    os << "Node {" << std::endl;
    os << "    name: " << Name() << std::endl;
    os << "    library: " << Library() << std::endl;
    os << "    parameters: " << Params() << std::endl;
    os << "}";
  }
};
inline std::ostream &operator<<(std::ostream &os, const NodeConfig &cfg) {
  cfg.Dump(os);
  return os;
}

class ScheduleConfig {
  const nlohmann::json &cfg_;

public:
  ScheduleConfig(const nlohmann::json &cfg) : cfg_(cfg) {}
  void Dump(std::ostream &os) const {}
};
inline std::ostream &operator<<(std::ostream &os, const ScheduleConfig &cfg) {
  cfg.Dump(os);
  return os;
}

class AppConfig {
  nlohmann::json cfg_;

  std::vector<NodeConfig> nodes_;
  ScheduleConfig scheduler_cfg_;

public:
  AppConfig(nlohmann::json cfg)
      : cfg_(std::move(cfg)), scheduler_cfg_(cfg["schedule"]) {
    auto &&items = cfg_["nodes"].items();
    std::transform(
        items.begin(), items.end(), std::back_inserter(nodes_),
        [](auto &&item) { return NodeConfig(item.key(), item.value()); });
  }

  const std::vector<NodeConfig> &Nodes() const { return nodes_; }
  const ScheduleConfig &Schedule() const { return scheduler_cfg_; }

  bool CheckValid() const { return true; }
  void Dump(std::ostream &os) const {
    os << "AppConfig {" << std::endl;
    for (auto &&node : nodes_) {
      os << node << std::endl;
    }
    os << "}";
  }

  static AppConfig FromJson(const std::string &fname) {
    std::ifstream fs(fname);
    return AppConfig(nlohmann::json::parse(fs));
  }
};
inline std::ostream &operator<<(std::ostream &os, const AppConfig &cfg) {
  cfg.Dump(os);
  return os;
}

} // namespace gsched
