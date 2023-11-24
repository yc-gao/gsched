#pragma once
#include <chrono>
#include <unordered_map>

#include "config/config.h"
#include "logging.h"

namespace gsched {

struct PipelineDesc {
  struct EpochDesc {
    std::string epoch;
    std::string node;
    std::size_t wcet;
    std::vector<std::string> deps;

    int degree;

    EpochDesc(const SchedulerConfig::PipelineEntry::EpochEntry &entry)
        : epoch(entry.epoch), node(entry.node), wcet(entry.wcet),
          deps(entry.deps) {}
  };

  std::string name;
  std::chrono::nanoseconds period;
  std::vector<EpochDesc> epoch_desc;

  std::unordered_map<std::string, EpochDesc *> epoch2desc;
  std::unordered_map<EpochDesc *, std::set<EpochDesc *>> rdeps;

  std::set<EpochDesc *> waiting_set;
  std::set<EpochDesc *> running_set;

  std::set<std::string> cached_askrun;

  std::chrono::nanoseconds off{0};

  PipelineDesc(
      std::string name, std::size_t period,
      const std::vector<SchedulerConfig::PipelineEntry::EpochEntry> &epochs)
      : name(std::move(name)), period(period) {}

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

  SchedulerConfig cfg_;
  std::vector<PipelineDesc> pipelines_;

  std::unordered_map<std::string, std::size_t> node2pipeline_;

public:
  SchedulerPolicy(const AppConfig &cfg) : cfg_(cfg.sche_cfg) {
    std::transform(cfg_.pipelines.begin(), cfg_.pipelines.end(),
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
