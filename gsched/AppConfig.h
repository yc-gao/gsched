#pragma once
#include <algorithm>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

namespace gsched {

struct NodeConfig {
  std::string library;
  std::map<std::string, std::string> parameters;
};

struct ConnectionConfig {
  std::string src;
  std::vector<std::string> dst;
};

struct AppConfig {
  std::string name;
  std::map<std::string, NodeConfig> nodes;
  std::map<std::string, ConnectionConfig> connections;

  static AppConfig FromFile(const std::string &fname);
  static AppConfig FromString(const std::string &str);
};

inline void to_json(nlohmann::json &j, const NodeConfig &node) {
  j = nlohmann::json{{"library", node.library},
                     {"parameters", node.parameters}};
}
inline void from_json(const nlohmann::json &j, NodeConfig &node) {
  j.at("library").get_to(node.library);
  j.at("parameters").get_to(node.parameters);
}

inline void to_json(nlohmann::json &j, const ConnectionConfig &connect) {
  j = nlohmann::json{{"src", connect.src}, {"dst", connect.dst}};
}
inline void from_json(const nlohmann::json &j, ConnectionConfig &connect) {
  j.at("src").get_to(connect.src);
  j.at("dst").get_to(connect.dst);
}

inline void to_json(nlohmann::json &j, const AppConfig &app) {
  j = nlohmann::json{{"name", app.name},
                     {"nodes", app.nodes},
                     {"connections", app.connections}};
}
inline void from_json(const nlohmann::json &j, AppConfig &node) {
  j.at("name").get_to(node.name);
  j.at("nodes").get_to(node.nodes);
  j.at("connections").get_to(node.connections);
}

inline AppConfig AppConfig::FromFile(const std::string &fname) {
  std::ifstream fs(fname);
  return nlohmann::json::parse(fs);
}
inline AppConfig FromString(const std::string &str) {
  return nlohmann::json::parse(str);
}
template <typename T> inline T CfgFromString(const std::string &str) {
  return nlohmann::json::parse(str);
}
template <typename T> inline T CfgFromFile(const std::string &fname) {
  std::ifstream fs(fname);
  return nlohmann::json::parse(fs);
}

template <typename T, typename... Args>
std::string DumpConfig(T &&item, Args &&...args) {
  nlohmann::json j = std::forward<T>(item);
  return j.dump(std::forward<Args>(args)...);
}

} // namespace gsched
