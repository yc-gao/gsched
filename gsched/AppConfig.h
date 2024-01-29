#pragma once
#include <fstream>
#include <vector>

#include "nlohmann/json.hpp"

namespace gsched {

template <typename T> struct BaseConfig {
  virtual ~BaseConfig() = default;

  std::string ToString(const int indent = 2) {
    nlohmann::json j = dynamic_cast<const T &>(*this);
    return j.dump(indent);
  }
  void ToFile(const std::string &fname) {
    std::ofstream of(fname);
    nlohmann::json j = dynamic_cast<const T &>(*this);
    of << j;
  }

  static T FromString(const std::string &str) {
    return nlohmann::json::parse(str);
  }
  static T FromFile(const std::string &fname) {
    std::ifstream fs(fname);
    return nlohmann::json::parse(fs);
  }
};

struct NodeConfig : public BaseConfig<NodeConfig> {
  std::string node;
  std::string library;
  std::string component;
  NLOHMANN_DEFINE_TYPE_INTRUSIVE(NodeConfig, node, library, component)
};

struct AppConfig : public BaseConfig<AppConfig> {
  std::string name;
  std::vector<NodeConfig> nodes;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE(AppConfig, name, nodes)
};

} // namespace gsched

namespace std {

inline void to_json(nlohmann::json &j,
                    const std::vector<gsched::NodeConfig> &nodes) {
  for (auto &&node : nodes) {
    nlohmann::json tmp = node;
    tmp.erase("node");
    j[node.node] = std::move(tmp);
  }
}
inline void from_json(const nlohmann::json &j,
                      std::vector<gsched::NodeConfig> &nodes) {
  for (auto &el : j.items()) {
    nlohmann::json val = el.value();
    val["node"] = el.key();
    gsched::NodeConfig node = val;
    nodes.emplace_back(std::move(node));
  }
}

}; // namespace std
