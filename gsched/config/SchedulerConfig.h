#pragma once
#include <map>
#include <vector>

#include <nlohmann/json.hpp>

#include "common.h"

namespace gsched {

struct SchedulerConfig : public Config<SchedulerConfig> {
  struct BindingEntry : public Config<BindingEntry> {
    std::vector<std::string> cpu;
  };
  friend void to_json(nlohmann::json &j, const BindingEntry &entry) {
    j = nlohmann::json{{"cpu", entry.cpu}};
  }
  friend void from_json(const nlohmann::json &j, BindingEntry &entry) {
    j.at("cpu").get_to(entry.cpu);
  }

  struct PipelineEntry : public Config<PipelineEntry> {
    struct EpochEntry : public Config<EpochEntry> {
      std::string identity;
      std::string node;
      std::size_t wcet;
    };
    friend void to_json(nlohmann::json &j, const EpochEntry &entry) {
      j = nlohmann::json{{"identity", entry.identity},
                         {"node", entry.node},
                         {"wcet", entry.wcet}};
    }
    friend void from_json(const nlohmann::json &j, EpochEntry &entry) {
      j.at("identity").get_to(entry.identity);
      j.at("node").get_to(entry.node);
      j.at("wcet").get_to(entry.wcet);
    }

    std::size_t period;
    std::vector<EpochEntry> epochs;
  };
  friend void to_json(nlohmann::json &j, const PipelineEntry &entry) {
    j = nlohmann::json{{"period", entry.period}, {"epochs", entry.epochs}};
  }
  friend void from_json(const nlohmann::json &j, PipelineEntry &entry) {
    j.at("period").get_to(entry.period);
    j.at("epochs").get_to(entry.epochs);
  }

  std::map<std::string, BindingEntry> bind;
  std::map<std::string, PipelineEntry> pipelines;
};
inline void to_json(nlohmann::json &j, const SchedulerConfig &cfg) {
  j = nlohmann::json{{"binding", cfg.bind}, {"pipelines", cfg.pipelines}};
}
inline void from_json(const nlohmann::json &j, SchedulerConfig &cfg) {
  j.at("binding").get_to(cfg.bind);
  j.at("pipelines").get_to(cfg.pipelines);
}

} // namespace gsched
