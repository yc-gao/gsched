#pragma once
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ConnConfig.h"
#include "NodeConfig.h"
#include "common.h"

namespace gsched {

struct SchedulerConfig : public Config<SchedulerConfig> {
  struct BindingEntry {
    std::vector<std::string> cpu;
  };
  friend void to_json(nlohmann::json &j, const BindingEntry &entry) {
    j = nlohmann::json{{"cpu", entry.cpu}};
  }
  friend void from_json(const nlohmann::json &j, BindingEntry &entry) {
    j.at("cpu").get_to(entry.cpu);
  }

  std::map<std::string, BindingEntry> bind;
};
inline void to_json(nlohmann::json &j, const SchedulerConfig &cfg) {
  j = nlohmann::json{{"binding", cfg.bind}};
}
inline void from_json(const nlohmann::json &j, SchedulerConfig &cfg) {
  j.at("binding").get_to(cfg.bind);
}

struct AppConfig : public Config<AppConfig> {
  std::string name;
  NodeConfig node_cfg;
  ConnConfig conn_cfg;
  SchedulerConfig sche_cfg;
};

inline void to_json(nlohmann::json &j, const AppConfig &cfg) {
  j = nlohmann::json{{"name", cfg.name},
                     {"nodes", cfg.node_cfg.nodes},
                     {"connections", cfg.conn_cfg.conns},
                     {"schedule", cfg.sche_cfg}};
}
inline void from_json(const nlohmann::json &j, AppConfig &cfg) {
  j.at("name").get_to(cfg.name);
  j.at("nodes").get_to(cfg.node_cfg.nodes);
  j.at("connections").get_to(cfg.conn_cfg.conns);
  j.at("schedule").get_to(cfg.sche_cfg);
}

} // namespace gsched
