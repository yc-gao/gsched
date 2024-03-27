#pragma once
#include <fstream>
#include <vector>

#include "nlohmann/json.hpp"

namespace gsched {

template <typename T>
struct BaseConfig {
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
  struct RefEntry : public BaseConfig<RefEntry> {
    // WARNING: same frame default
    std::int64_t off{0};
    std::int64_t factor{1};
    std::int64_t poff{0};
    std::int64_t pfactor{1};

    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(RefEntry, off, factor, poff,
                                                pfactor)
  };

  std::string node;
  std::string library;
  std::string component;
  std::uint64_t wcet;
  std::uint64_t buf_size;
  std::uint64_t keep_frame{5};  // WARNING: default keep 5 frame data
  std::vector<std::map<std::string, RefEntry>> refs;
  std::unordered_map<std::string, std::string> params;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(NodeConfig, node, library,
                                              component, wcet, buf_size,
                                              keep_frame, refs, params)
};

struct ConnConfig : public BaseConfig<ConnConfig> {
  std::string channel;
  std::string src;
  std::vector<std::string> dsts;
  NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(ConnConfig, channel, src, dsts)
};

struct PipelineConfig : public BaseConfig<PipelineConfig> {
  struct PipelineEntry : public BaseConfig<PipelineEntry> {
    struct RefEntry : public BaseConfig<RefEntry> {
      std::int64_t off{0};
      std::uint64_t factor{1};
      std::int64_t poff{0};
      std::uint64_t pfactor{1};
      std::uint64_t limit{1};

      NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(RefEntry, off, factor, poff,
                                                  pfactor, limit)
    };
    std::string node;
    std::uint64_t timestamp;

    std::vector<std::map<std::string, RefEntry>> refs;

    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(PipelineEntry, node, timestamp,
                                                refs)
  };

  std::vector<PipelineEntry> loop;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(PipelineConfig, loop)
};

struct ProcessConfig : public BaseConfig<ProcessConfig> {
  std::string name;
  std::vector<std::string> argv;
  std::string type{"custom"};
  std::vector<std::string> nodes;
  std::vector<std::string> environ;
  std::vector<std::string> cpus;
  NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(ProcessConfig, name, argv, type,
                                              nodes, environ, cpus)
};

struct AppConfig : public BaseConfig<AppConfig> {
  std::string name;
  std::vector<NodeConfig> nodes;
  std::vector<ConnConfig> conns;
  PipelineConfig pipeline;
  std::vector<ProcessConfig> processes;

  NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(AppConfig, name, nodes, conns,
                                              pipeline, processes)
};

}  // namespace gsched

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

inline void to_json(nlohmann::json &j,
                    const std::vector<gsched::ProcessConfig> &processes) {
  for (auto &&proc : processes) {
    nlohmann::json tmp = proc;
    tmp.erase("name");
    j[proc.name] = std::move(tmp);
  }
}
inline void from_json(const nlohmann::json &j,
                      std::vector<gsched::ProcessConfig> &processes) {
  for (auto &el : j.items()) {
    nlohmann::json val = el.value();
    val["name"] = el.key();
    gsched::ProcessConfig proc = val;
    processes.emplace_back(std::move(proc));
  }
}

};  // namespace std
