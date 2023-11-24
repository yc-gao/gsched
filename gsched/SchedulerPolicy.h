#pragma once
#include <chrono>
#include <unordered_map>

#include "config/config.h"
#include "logging.h"

namespace gsched {

struct PipelineDesc {
  const std::string name;
  const std::chrono::nanoseconds period;
  const std::vector<SchedulerConfig::PipelineEntry::EpochEntry> epochs;

  std::set<std::string> cached_askrun;
  std::chrono::nanoseconds off{0};

  PipelineDesc(std::string name, std::size_t period,
               std::vector<SchedulerConfig::PipelineEntry::EpochEntry> epochs)
      : name(std::move(name)), period(period), epochs(std::move(epochs)) {}

  void EmitAskRun(std::string node) { cached_askrun.emplace(std::move(node)); }

  // {"", ...} for nop
  std::pair<std::string, std::chrono::nanoseconds>
  NextRunnable(std::chrono::time_point<std::chrono::steady_clock> tm) {
    if (cached_askrun.empty()) {
      return {"", std::chrono::nanoseconds(0)};
    } else {
      auto iter = cached_askrun.begin();
      auto node = *iter;
      cached_askrun.erase(iter);
      return {node, std::chrono::nanoseconds(0)};
    }
  }
  void PopRunnable(
      const std::pair<std::string, std::chrono::nanoseconds> &runnable) {}
};

class SchedulerPolicy {
  std::vector<PipelineDesc> pipelines_;

  std::unordered_map<std::string, std::size_t> node2pipeline_;

public:
  SchedulerPolicy(const AppConfig &cfg) {
    std::transform(cfg.sche_cfg.pipelines.begin(), cfg.sche_cfg.pipelines.end(),
                   std::back_inserter(pipelines_), [this](auto &&item) {
                     for (auto &&epoch : item.second.epochs) {
                       node2pipeline_[epoch.node] = pipelines_.size();
                     }
                     return PipelineDesc{item.first, item.second.period,
                                         item.second.epochs};
                   });
  }

  void EmitAskRun(std::string node) {
    auto iter = node2pipeline_.find(node);
    if (iter == node2pipeline_.end()) {
      LOG(ERROR)
          << "SchedulerPolicy emit askrun failed, no pipeline contain node "
          << node;
      return;
    }
    pipelines_[iter->second].EmitAskRun(std::move(node));
  }

  // {"", ...} for nop
  std::pair<std::string, std::chrono::nanoseconds> NextRunnable() {
    auto tm = std::chrono::steady_clock::now();

    std::pair<std::string, std::chrono::nanoseconds> ret{
        "", std::chrono::nanoseconds(0)};

    for (auto &&pipeline : pipelines_) {
      auto runnable = pipeline.NextRunnable(tm);
      if (runnable.first.empty()) {
        continue;
      }
      if (!ret.second.count()) {
        pipeline.PopRunnable(runnable);
        return runnable;
      } else {
        if (ret.first.empty() || ret.second > runnable.second) {
          ret = runnable;
        }
      }
    }

    return ret;
  }
};

} // namespace gsched
