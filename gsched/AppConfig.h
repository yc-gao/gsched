#pragma once
#include <algorithm>
#include <fstream>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

namespace gsched {

template <typename C> struct Config {
  static C FromString(const std::string &str) {
    return nlohmann::json::parse(str);
  }
  static C FromFile(const std::string &fname) {
    std::ifstream fs(fname);
    return nlohmann::json::parse(fs);
  }
  template <typename... Args> std::string Dump(Args &&...args) const {
    nlohmann::json j = *static_cast<const C *>(this);
    return j.dump(std::forward<Args>(args)...);
  }
};

struct NodeConfig : public Config<NodeConfig> {
  struct Entry : public Config<Entry> {
    std::string library;
    std::string component;
    std::map<std::string, std::string> parameters;
    std::vector<std::string> resources;
  };
  std::map<std::string, Entry> nodes;

  friend void to_json(nlohmann::json &j, const Entry &entry) {
    j = nlohmann::json{{"library", entry.library},
                       {"component", entry.component},
                       {"resources", entry.resources},
                       {"parameters", entry.parameters}};
  }
  friend void from_json(const nlohmann::json &j, Entry &entry) {
    j.at("library").get_to(entry.library);
    j.at("component").get_to(entry.component);
    j.at("resources").get_to(entry.resources);
    j.at("parameters").get_to(entry.parameters);
  }
};
inline void to_json(nlohmann::json &j, const NodeConfig &cfg) { j = cfg.nodes; }
inline void from_json(const nlohmann::json &j, NodeConfig &cfg) {
  j.get_to(cfg.nodes);
}

struct ConnConfig : public Config<ConnConfig> {
  struct Entry {
    std::string src;
    std::set<std::string> dst;
  };
  std::map<std::string, Entry> conns;

  friend void to_json(nlohmann::json &j, const Entry &entry) {
    j = nlohmann::json{{"src", entry.src}, {"dst", entry.dst}};
  }
  friend void from_json(const nlohmann::json &j, Entry &entry) {
    j.at("src").get_to(entry.src);
    j.at("dst").get_to(entry.dst);
  }
};
inline void to_json(nlohmann::json &j, const ConnConfig &cfg) { j = cfg.conns; }
inline void from_json(const nlohmann::json &j, ConnConfig &cfg) {
  j.get_to(cfg.conns);
}

struct SchedulerConfig : public Config<SchedulerConfig> {
  struct Epoch : public Config<Epoch> {
    std::uint64_t frame;
    std::uint64_t wcet;
    std::vector<std::string> deps;
  };
  friend void to_json(nlohmann::json &j, const Epoch &entry) {
    j = nlohmann::json{
        {"frame", entry.frame}, {"wcet", entry.wcet}, {"deps", entry.deps}};
  }
  friend void from_json(const nlohmann::json &j, Epoch &entry) {
    j.at("frame").get_to(entry.frame);
    j.at("wcet").get_to(entry.wcet);
    j.at("deps").get_to(entry.deps);
  }

  std::uint64_t period;
  std::map<std::string, Epoch> epochs;
};
inline void to_json(nlohmann::json &j, const SchedulerConfig &cfg) {
  j = nlohmann::json{{"period", cfg.period}, {"epochs", cfg.epochs}};
}
inline void from_json(const nlohmann::json &j, SchedulerConfig &cfg) {
  j.at("period").get_to(cfg.period);
  j.at("epochs").get_to(cfg.epochs);
}

struct ResourceConfig : public Config<ResourceConfig> {
  std::map<std::string, std::vector<std::string>> resources;
};
inline void to_json(nlohmann::json &j, const ResourceConfig &cfg) {
  j = cfg.resources;
}
inline void from_json(const nlohmann::json &j, ResourceConfig &cfg) {
  j.get_to(cfg.resources);
}

struct AppConfig : public Config<AppConfig> {
  std::string name;
  NodeConfig node_cfg;
  ConnConfig conn_cfg;
  SchedulerConfig sche_cfg;
  ResourceConfig res_cfg;
};

inline void to_json(nlohmann::json &j, const AppConfig &cfg) {
  j = nlohmann::json{{"name", cfg.name},
                     {"nodes", cfg.node_cfg.nodes},
                     {"connections", cfg.conn_cfg.conns},
                     {"schedule", cfg.sche_cfg},
                     {"resources", cfg.res_cfg.resources}};
}
inline void from_json(const nlohmann::json &j, AppConfig &cfg) {
  j.at("name").get_to(cfg.name);
  j.at("nodes").get_to(cfg.node_cfg.nodes);
  j.at("connections").get_to(cfg.conn_cfg.conns);
  j.at("schedule").get_to(cfg.sche_cfg);
  j.at("resources").get_to(cfg.res_cfg.resources);
}

} // namespace gsched
