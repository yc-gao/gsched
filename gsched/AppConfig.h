#pragma once
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace gsched {

struct GschedConfig {
  template <typename T>
  static auto Get(const nlohmann::json &j, const std::string &key, T &&val) {
    if (j.contains(key)) {
      return Get<std::remove_cv_t<std::remove_reference_t<T>>>(j, key);
    } else {
      return val;
    }
  }
  template <typename T>
  static T Get(const nlohmann::json j, const std::string &key) {
    return j.at(key).template get<T>();
  }

  template <typename T> static T FromString(const std::string &str) {
    return nlohmann::json::parse(str);
  }
  template <typename T> static T FromFile(const std::string &fname) {
    std::ifstream fs(fname);
    return nlohmann::json::parse(fs);
  }
  template <typename T, typename... Args>
  static std::string Dump(const T &val, Args &&...args) {
    nlohmann::json j = val;
    return j.dump(std::forward<Args>(args)...);
  }
};

struct NodeConfig {
  std::string name;
  std::string library;
  std::string component;
  std::map<std::string, std::string> parameters;

  friend void to_json(nlohmann::json &j, const NodeConfig &cfg) {
    j = nlohmann::json{{"name", cfg.name},
                       {"library", cfg.library},
                       {"component", cfg.component},
                       {"parameters", cfg.parameters}};
  }
  friend void from_json(const nlohmann::json &j, NodeConfig &cfg) {
    j.at("name").get_to(cfg.name);
    j.at("library").get_to(cfg.library);
    j.at("component").get_to(cfg.component);
    j.at("parameters").get_to(cfg.parameters);
  }
};

struct ConnConfig {
  std::string channel;
  std::string src;
  std::set<std::string> dst;

  friend void to_json(nlohmann::json &j, const ConnConfig &cfg) {
    j = nlohmann::json{
        {"channel", cfg.channel}, {"src", cfg.src}, {"dst", cfg.dst}};
  }
  friend void from_json(const nlohmann::json &j, ConnConfig &cfg) {
    j.at("channel").get_to(cfg.channel);
    j.at("src").get_to(cfg.src);
    j.at("dst").get_to(cfg.dst);
  }
};

struct SchedulerConfig {
  struct BindingEntry {
    std::string node;
    std::vector<std::string> cpu;
  };

  struct PipelineEntry {
    struct EpochEntry {
      std::string node;
      std::size_t frame;
      std::size_t wcet;
      std::vector<std::string> deps;

      friend void to_json(nlohmann::json &j, const EpochEntry &entry) {
        j = nlohmann::json{{"node", entry.node},
                           {"frame", entry.frame},
                           {"wcet", entry.wcet},
                           {"deps", entry.deps}};
      }
      friend void from_json(const nlohmann::json &j, EpochEntry &entry) {
        j.at("node").get_to(entry.node);
        entry.frame = GschedConfig::Get(j, "frame", 1);
        j.at("wcet").get_to(entry.wcet);
        entry.deps = GschedConfig::Get(j, "deps", std::vector<std::string>());
      }
    };

    std::string name;
    std::size_t period;
    std::vector<EpochEntry> epochs;
  };

  std::vector<BindingEntry> bindings;
  std::vector<PipelineEntry> pipelines;

  friend void to_json(nlohmann::json &j, const SchedulerConfig &cfg) {
    auto bindings = nlohmann::json();
    for (auto &&binding : cfg.bindings) {
      bindings[binding.node] = nlohmann::json{{"cpu", binding.cpu}};
    }
    auto pipelines = nlohmann::json();
    for (auto &&pipeline : cfg.pipelines) {
      pipelines[pipeline.name] = nlohmann::json{{"period", pipeline.period},
                                                {"epochs", pipeline.epochs}};
    }
    j = nlohmann::json{{"bindings", bindings}, {"pipelines", pipelines}};
  }
  friend void from_json(const nlohmann::json &j, SchedulerConfig &cfg) {
    for (auto &&item : j.at("bindings").items()) {
      cfg.bindings.emplace_back(BindingEntry{
          item.key(),
          item.value().at("cpu").get<std::vector<std::string>>(),
      });
    }
    for (auto &&item : j.at("pipelines").items()) {
      cfg.pipelines.emplace_back(PipelineEntry{
          item.key(), item.value().at("period").get<std::size_t>(),
          item.value()
              .at("epochs")
              .get<std::vector<PipelineEntry::EpochEntry>>()});
    }
  }
};

struct AppConfig {
  std::string name;
  std::vector<NodeConfig> nodes;
  std::vector<ConnConfig> conns;
  SchedulerConfig sche;

  friend void to_json(nlohmann::json &j, const AppConfig &cfg) {
    auto nodes = nlohmann::json();
    for (auto &node : cfg.nodes) {
      nodes[node.name] = nlohmann::json{{"library", node.library},
                                        {"component", node.component},
                                        {"parameters", node.parameters}};
    }
    j = nlohmann::json{{"name", cfg.name},
                       {"nodes", nodes},
                       {"connections", cfg.conns},
                       {"schedule", cfg.sche}};
  }

  friend void from_json(const nlohmann::json &j, AppConfig &cfg) {
    j.at("name").get_to(cfg.name);
    for (auto &&item : j.at("nodes").items()) {
      cfg.nodes.emplace_back(NodeConfig{
          item.key(),
          item.value().at("library").get<std::string>(),
          item.value().at("component").get<std::string>(),
          item.value()
              .at("parameters")
              .get<std::map<std::string, std::string>>(),
      });
    }
    if (j.contains("connections")) {
      j.at("connections").get_to(cfg.conns);
    }
    if (j.contains("schedule")) {
      j.at("schedule").get_to(cfg.sche);
    }
  }
};

} // namespace gsched
