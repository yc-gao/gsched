#pragma once
#include <map>

#include <nlohmann/json.hpp>

#include "common.h"

namespace gsched {

struct NodeConfig : public Config<NodeConfig> {
  struct Entry : public Config<Entry> {
    std::string library;
    std::string component;
    std::map<std::string, std::string> parameters;
  };
  friend void to_json(nlohmann::json &j, const Entry &entry) {
    j = nlohmann::json{{"library", entry.library},
                       {"component", entry.component},
                       {"parameters", entry.parameters}};
  }
  friend void from_json(const nlohmann::json &j, Entry &entry) {
    j.at("library").get_to(entry.library);
    j.at("component").get_to(entry.component);
    j.at("parameters").get_to(entry.parameters);
  }

  std::map<std::string, Entry> nodes;
};
inline void to_json(nlohmann::json &j, const NodeConfig &cfg) { j = cfg.nodes; }
inline void from_json(const nlohmann::json &j, NodeConfig &cfg) {
  j.get_to(cfg.nodes);
}

} // namespace gsched
