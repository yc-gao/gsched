#pragma once
#include <map>
#include <vector>

#include <nlohmann/json.hpp>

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

} // namespace gsched
