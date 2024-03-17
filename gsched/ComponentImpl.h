#pragma once

#include <cstdint>
#include <unordered_map>

#include "gsched/AppConfig.h"
#include "gsched/Component.h"

namespace gsched {

class Component::ComponentImpl {
  gsched::AppConfig cfg_;
  gsched::NodeConfig node_;

  std::int64_t frame_{0};

  std::shared_ptr<void> buf_;
  // WARNING: unsupport multi node to one channel
  std::unordered_map<std::string, std::shared_ptr<void>> node2buf_;
  std::unordered_map<std::string, std::string> channel2node_;

public:
  void Init(gsched::AppConfig cfg, gsched::NodeConfig node_cfg);
  void Init1();

  void SetFrame(std::int64_t frame) { frame_ = frame; }
  std::int64_t GetFrame() const { return frame_; }

  const std::unordered_map<std::string, std::string> &Params() const {
    return node_.params;
  }
  const std::string &Param(const std::string &key) const {
    return node_.params.at(key);
  }
  std::string Param(const std::string &key, std::string def) const {
    auto iter = node_.params.find(key);
    if (iter != node_.params.end()) {
      return iter->second;
    } else {
      return def;
    }
  }
  void *Prepare(std::size_t size);
  void Commit(const std::string &channel, std::size_t size);
  bool Fetch(const std::string &channel, const void **addr, std::size_t *size);

  void PreProc() {}
  void PostProc() {}
};

} // namespace gsched
