#pragma once
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ConnConfig.h"
#include "NodeConfig.h"
#include "SchedulerConfig.h"
#include "common.h"

namespace gsched {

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
