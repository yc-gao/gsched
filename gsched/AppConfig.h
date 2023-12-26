#pragma once

#include <fstream>
#include <set>
#include <string>

#include "nlohmann/json.hpp"
#include "nlohmann/json_fwd.hpp"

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
  template <typename... Args>
  static std::string Dump(const T &val, Args &&...args) {
    nlohmann::json j = val;
    return j.dump(std::forward<Args>(args)...);
  }
};

struct NodeConfig : public BaseConfig<NodeConfig> {
  std::string node;
  std::string library;
  std::string component;
  std::map<std::string, std::string> parameters;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE(NodeConfig, node, library, component,
                                 parameters)
};

struct ConnConfig : public BaseConfig<ConnConfig> {
  std::string channel;
  std::string src;
  std::set<std::string> dst;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE(ConnConfig, channel, src, dst)
};

struct SchedulerConfig {
  struct ResourceEntry {
    std::vector<std::string> cpus;
    std::string policy;
    int priority;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(ResourceEntry, cpus, policy,
                                                priority)
  };
  struct PipelineEntry {
    struct EpochEntry {
      std::string epoch;
      std::string node;
      std::size_t frame;
      std::size_t wcet;
      std::vector<std::string> deps;

      NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(EpochEntry, epoch, node,
                                                  frame, wcet, deps)
    };

    std::string name;
    std::size_t period;
    std::vector<EpochEntry> startup;
    std::vector<EpochEntry> epochs;
    std::vector<EpochEntry> shutdown;

    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(PipelineEntry, name, period,
                                                startup, epochs, shutdown)
  };

  std::unordered_map<std::string, ResourceEntry> resources;
  std::vector<PipelineEntry> pipelines;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE(SchedulerConfig, resources, pipelines)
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

inline void
to_json(nlohmann::json &j,
        const std::vector<gsched::SchedulerConfig::PipelineEntry> &pipelines) {
  for (auto &&pipeline : pipelines) {
    nlohmann::json tmp = pipeline;
    tmp.erase("name");
    j[pipeline.name] = std::move(tmp);
  }
}
inline void
from_json(const nlohmann::json &j,
          std::vector<gsched::SchedulerConfig::PipelineEntry> &pipelines) {
  for (auto &el : j.items()) {
    nlohmann::json val = el.value();
    val["name"] = el.key();
    gsched::SchedulerConfig::PipelineEntry pipeline = val;
    pipelines.emplace_back(std::move(pipeline));
  }
}

} // namespace std
