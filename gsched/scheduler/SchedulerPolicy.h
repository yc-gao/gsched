#pragma once
#include <chrono>
#include <iostream>
#include <unordered_map>

#include "gsched/config/config.h"
#include "gsched/support/logging.h"

namespace gsched {

struct PipelineDesc {
  struct EpochDesc {
    std::string node;
    std::size_t frame;
    std::size_t wcet;

    std::size_t fidx;
    std::vector<EpochDesc *> deps;
    std::size_t degree;
  };
  const std::string name;
  const std::chrono::nanoseconds period;
  const std::vector<SchedulerConfig::PipelineEntry::EpochEntry> epochs;

  std::vector<EpochDesc> descs;
  std::unordered_map<EpochDesc *, std::set<EpochDesc *>> rdeps;

  std::set<EpochDesc *> s1;
  std::set<EpochDesc *> s2;
  std::set<std::string> cached_askrun;
  std::chrono::nanoseconds off{0};

  PipelineDesc(std::string name, std::size_t period,
               std::vector<SchedulerConfig::PipelineEntry::EpochEntry> epochs)
      : name(std::move(name)), period(period), epochs(std::move(epochs)) {
    // setup descs
    for (auto &&epoch : this->epochs) {
      for (std::size_t i = 0; i < epoch.frame; i++) {
        descs.emplace_back(EpochDesc{epoch.node, epoch.frame, epoch.wcet, i});
      }
    }
    {
      std::size_t index = 0;
      for (auto &&epoch : this->epochs) {
        for (std::size_t i = 1; i < epoch.frame; i++) {
          EpochDesc *prev_desc = &descs[index + i - 1];
          EpochDesc *desc = &descs[index + i];
          desc->deps.emplace_back(prev_desc);
        }
        EpochDesc *desc = &descs[index];
        for (auto &&dep : epoch.sdeps) {
          auto iter =
              std::find_if(descs.rbegin(), descs.rend(),
                           [&](auto &&epoch) { return epoch.node == dep; });
          if (iter != descs.rend()) {
            desc->deps.emplace_back(&*iter);
          } else {
            GSCHED_LOG(FATAL) << "cannot find sdep " << dep;
          }
        }
        for (auto &&dep : epoch.deps) {
          auto iter =
              std::find_if(descs.begin(), descs.end(),
                           [&](auto &&epoch) { return epoch.node == dep; });
          if (iter != descs.end()) {
            desc->deps.emplace_back(&*iter);
          } else {
            GSCHED_LOG(FATAL) << "cannot find dep " << dep;
          }
        }
        index += epoch.frame;
      }
    }

    // setup rdeps
    for (auto &&desc : descs) {
      for (auto dep : desc.deps) {
        rdeps[dep].emplace(&desc);
      }
    }
  }

  void EmitAskRun(std::string node) {
    auto iter = std::find_if(s2.begin(), s2.end(),
                             [&](auto &desc) { return desc->node == node; });
    if (iter != s2.end()) {
      EpochDesc *desc = *iter;
      s2.erase(iter);
      for (EpochDesc *dep : rdeps[desc]) {
        dep->degree--;
      }
    }
    cached_askrun.emplace(std::move(node));
  }

  // {"", ...} for nop
  std::pair<std::string, std::chrono::nanoseconds>
  NextRunnable(std::chrono::time_point<std::chrono::steady_clock> tm) {
    if (s1.empty() && s2.empty()) {
      tm -= off;
      if (tm.time_since_epoch() > period) {
        off += tm.time_since_epoch();
        std::transform(descs.begin(), descs.end(), std::inserter(s1, s1.end()),
                       [](auto &desc) {
                         desc.degree = desc.deps.size();
                         return &desc;
                       });
      } else {
        return {"delay", period - tm.time_since_epoch()};
      }
    }
    auto iter = std::find_if(s1.begin(), s1.end(), [&](auto &desc) {
      return !desc->degree && cached_askrun.count(desc->node);
    });
    if (iter != s1.end()) {
      EpochDesc *desc = *iter;
      return {desc->node, std::chrono::nanoseconds(0)};
    }
    return {"", std::chrono::nanoseconds(0)};
  }
  void PopRunnable() {
    auto iter = std::find_if(s1.begin(), s1.end(), [&](auto &desc) {
      return !desc->degree && cached_askrun.count(desc->node);
    });
    CHECK(iter != s1.end()) << "pop non exist runnable";

    EpochDesc *desc = *iter;
    s1.erase(iter);
    cached_askrun.erase(desc->node);
    s2.emplace(desc);
  }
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
      GSCHED_LOG(ERROR)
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
      if (!runnable.second.count()) {
        pipeline.PopRunnable();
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
