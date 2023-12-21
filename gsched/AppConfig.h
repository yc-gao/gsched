#pragma once

#include <fstream>
#include <set>
#include <string>

#include "nlohmann/json.hpp"

namespace gsched {

template <typename T> struct BaseConfig {
  virtual ~BaseConfig() {}

  static T FromString(const std::string &str) {
    return nlohmann::json::parse(str);
  }
  static T FromFile(const std::string &fname) {
    std::ifstream fs(fname);
    return nlohmann::json::parse(fs);
  }
  template <typename... Args> std::string Dump(Args &&...args) {
    nlohmann::json j = dynamic_cast<const T &>(*this);
    return j.dump(std::forward<Args>(args)...);
  }
};

struct NodeConfig {
  std::string node;
  std::string library;
  std::string component;
  std::map<std::string, std::string> parameters;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE(NodeConfig, library, component, parameters)
};

struct ConnConfig {
  std::string channel;
  std::string src;
  std::set<std::string> dst;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE(ConnConfig, channel, src, dst)
};

struct SchedulerConfig {
  struct PipelineEntry {
    struct EpochEntry {
      std::string node;
      std::size_t frame;
      std::size_t wcet;
      std::vector<std::string> deps;

      NLOHMANN_DEFINE_TYPE_INTRUSIVE(EpochEntry, node, frame, wcet)
    };

    std::string name;
    std::size_t period;
    std::vector<EpochEntry> epochs;

    NLOHMANN_DEFINE_TYPE_INTRUSIVE(PipelineEntry, period, epochs)
  };

  std::vector<PipelineEntry> pipelines;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE(SchedulerConfig, pipelines)
};

struct AppConfig : public BaseConfig<AppConfig> {
  std::string name;
  std::vector<NodeConfig> nodes;
  std::vector<ConnConfig> conns;
  SchedulerConfig schedule;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE(AppConfig, name, nodes, conns, schedule)
};

} // namespace gsched

namespace std {

inline void to_json(nlohmann::json &j,
                    const std::vector<gsched::NodeConfig> &nodes) {
  for (auto &&node : nodes) {
    j[node.node] = node;
  }
}
inline void from_json(const nlohmann::json &j,
                      std::vector<gsched::NodeConfig> &nodes) {
  for (auto &el : j.items()) {
    gsched::NodeConfig node = el.value();
    node.node = el.key();
    nodes.emplace_back(std::move(node));
  }
}

inline void
to_json(nlohmann::json &j,
        const std::vector<gsched::SchedulerConfig::PipelineEntry> &pipelines) {
  for (auto &&pipeline : pipelines) {
    j[pipeline.name] = pipeline;
  }
}
inline void
from_json(const nlohmann::json &j,
          std::vector<gsched::SchedulerConfig::PipelineEntry> &nodes) {
  for (auto &el : j.items()) {
    gsched::SchedulerConfig::PipelineEntry pipeline = el.value();
    pipeline.name = el.key();
    nodes.emplace_back(std::move(pipeline));
  }
}

} // namespace std
