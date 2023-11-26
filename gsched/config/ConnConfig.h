#pragma once
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "common.h"

namespace gsched {

struct ConnConfig : public Config<ConnConfig> {
  struct Entry {
    std::string channel;
    std::string src;
    std::set<std::string> dst;
  };
  friend void to_json(nlohmann::json &j, const Entry &entry) {
    j = nlohmann::json{
        {"channel", entry.channel}, {"src", entry.src}, {"dst", entry.dst}};
  }
  friend void from_json(const nlohmann::json &j, Entry &entry) {
    j.at("channel").get_to(entry.channel);
    j.at("src").get_to(entry.src);
    j.at("dst").get_to(entry.dst);
  }

  std::vector<Entry> conns;
};
inline void to_json(nlohmann::json &j, const ConnConfig &cfg) { j = cfg.conns; }
inline void from_json(const nlohmann::json &j, ConnConfig &cfg) {
  j.get_to(cfg.conns);
}

} // namespace gsched
