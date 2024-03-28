#pragma once

#include <cstdint>
#include <cstdlib>
#include <unordered_map>

#include "AppConfig.h"
#include "gsched/Component.h"
#include "utils/ShmRingbuf.h"

namespace gsched {

class Component::ComponentImpl {
  gsched::AppConfig cfg_;
  gsched::NodeConfig node_;

  std::vector<std::map<std::string, PipelineEntry::RefEntry>> refs_;

  std::int64_t frame_{0};

  std::shared_ptr<util::ShmRingbuf> buf_;
  // WARNING: unsupport multi node to one channel
  std::unordered_map<std::string, std::shared_ptr<util::ShmRingbuf>> node2buf_;
  std::unordered_map<std::string, std::string> channel2node_;

 public:
  void Init(gsched::AppConfig cfg, gsched::NodeConfig node_cfg);

  void SetFrame(std::int64_t frame) { frame_ = frame; }
  std::int64_t GetFrame() const { return frame_; }

  const std::string &GetParam(const std::string &key) const {
    return node_.params.at(key);
  }
  bool GetParam(const std::string &key, std::string *val) const {
    auto iter = node_.params.find(key);
    if (iter != node_.params.end()) {
      *val = iter->second;
      return true;
    }
    if (const char *env_p = std::getenv(key.c_str())) {
      *val = std::string(env_p);
      return true;
    }
    return false;
  }

  void *Prepare(std::size_t size);
  bool Commit(const std::string &channel, std::size_t size);
  bool Fetch(const std::string &channel, const void **addr, std::size_t *size);
  void FetchAll(const std::string &channel,
                std::function<void(const void *, std::size_t)> cb);

  void PreProc();
  void PostProc();
};

}  // namespace gsched
