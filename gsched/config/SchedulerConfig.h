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
      std::string node;
      std::size_t frame;
      std::size_t wcet;
      std::vector<std::string> deps;
      std::vector<std::string> sdeps;
    };
    friend void to_json(nlohmann::json &j, const EpochEntry &entry) {
      j = nlohmann::json{{"node", entry.node},
                         {"frame", entry.frame},
                         {"wcet", entry.wcet},
                         {"deps", entry.deps},
                         {"sdeps", entry.sdeps}};
    }
    friend void from_json(const nlohmann::json &j, EpochEntry &entry) {
      entry.node = EpochEntry::Get<std::string>(j, "node");
      entry.frame = EpochEntry::Get(j, "frame", 1);
      entry.wcet = EpochEntry::Get<std::size_t>(j, "wcet");
      entry.deps = EpochEntry::Get(j, "deps", std::vector<std::string>());
      entry.sdeps = EpochEntry::Get(j, "sdeps", std::vector<std::string>());
    }

    std::size_t period;
    std::vector<EpochEntry> epochs;
  };
  friend void to_json(nlohmann::json &j, const PipelineEntry &entry) {
    j = nlohmann::json{{"period", entry.period}, {"epochs", entry.epochs}};
  }
  friend void from_json(const nlohmann::json &j, PipelineEntry &entry) {
    entry.period = PipelineEntry::Get<std::size_t>(j, "period");
    entry.epochs = PipelineEntry::Get(j, "epochs",
                                      std::vector<PipelineEntry::EpochEntry>());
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
