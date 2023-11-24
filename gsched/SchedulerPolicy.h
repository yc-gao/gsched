#pragma once
#include <chrono>
#include <unordered_map>

#include "config/config.h"
#include "logging.h"

namespace gsched {

class SchedulerPolicy {
  struct PipelineDesc {
    struct EpochDesc {
      std::string epoch;
      std::string node;
      std::size_t wcet;
      std::vector<std::string> deps;

      int degree;
      int status;

      EpochDesc(const SchedulerConfig::PipelineEntry::EpochEntry &entry)
          : epoch(entry.epoch), node(entry.node), wcet(entry.wcet),
            deps(entry.deps), degree(deps.size()), status(0) {}
    };

    std::string name;
    std::chrono::nanoseconds period;
    std::vector<EpochDesc> epoch_desc;

    std::unordered_map<std::string, EpochDesc *> node2epoch;
    std::unordered_map<EpochDesc *, std::set<EpochDesc *>> rdeps;

    std::set<EpochDesc *> waiting_set;
    std::set<EpochDesc *> running_set;

    std::set<std::string> cached_askrun;

    std::chrono::nanoseconds off{0};

    PipelineDesc(
        std::string name, std::size_t period,
        const std::vector<SchedulerConfig::PipelineEntry::EpochEntry> &epochs)
        : name(std::move(name)), period(period) {
      // setup epoch_desc
      std::copy(epochs.begin(), epochs.end(), std::back_inserter(epoch_desc));
      for (int i = 1; i < epoch_desc.size(); i++) {
        if (epoch_desc[i].deps.empty()) {
          epoch_desc[i].deps.emplace_back(epoch_desc[i - 1].epoch);
        }
      }
      // setup name2epoch
      for (auto &epoch : epoch_desc) {
        node2epoch.emplace(epoch.epoch, &epoch);
      }
      // setup rdeps
      for (auto &epoch : epoch_desc) {
        for (auto &&dep : epoch.deps) {
          rdeps[node2epoch[dep]].emplace(&epoch);
        }
      }
      // setup waiting_set
      for (auto &epoch : epoch_desc) {
        if (!epoch.degree) {
          waiting_set.emplace(&epoch);
        }
      }
    }

    void EmitAskRun(std::string node) {
      auto iter = std::find_if(running_set.begin(), running_set.end(),
                               [&](auto epoch) { return epoch->node == node; });
      if (iter != running_set.end()) {
        EpochDesc *epoch = *iter;
        if (epoch->status++ >= 2) {
          running_set.erase(epoch);
          for (auto rdep : rdeps[epoch]) {
            rdep->degree--;
            if (!rdep->degree) {
              waiting_set.emplace(rdep);
              if (cached_askrun.count(rdep->node)) {
                rdep->status++;
                cached_askrun.erase(rdep->node);
              }
            }
          }
        }
      }
      iter = std::find_if(waiting_set.begin(), waiting_set.end(),
                          [&](auto epoch) { return epoch->node == node; });
      if (iter != waiting_set.end()) {
        (*iter)->status++;
      }
      cached_askrun.emplace(std::move(node));
    }

    // {"", ...} for nan
    std::pair<std::string, std::chrono::nanoseconds>
    NextRunnable(std::chrono::time_point<std::chrono::steady_clock> tm) {
      for (auto epoch : waiting_set) {
        if (epoch->status >= 1) {
          return {epoch->node, std::chrono::nanoseconds(0)};
        }
      }
      if (waiting_set.empty() && !running_set.empty()) {
        return {"", std::chrono::nanoseconds(0)};
      }

      tm -= off;
      if (tm.time_since_epoch() > period) {
        LOG(ERROR) << "pipeline error";
        off = tm.time_since_epoch();
        // setup waiting_set
        for (auto &epoch : epoch_desc) {
          if (!epoch.degree) {
            waiting_set.emplace(&epoch);
          }
        }
        return NextRunnable(tm);
      } else {
        return {"delay", period - tm.time_since_epoch()};
      }
    }

    void
    Mark(const std::pair<std::string, std::chrono::nanoseconds> &runnable) {
      auto iter = std::find_if(
          waiting_set.begin(), waiting_set.end(),
          [&](auto &epoch) { return epoch->node == runnable.first; });
      if (iter != waiting_set.end()) {
        EpochDesc *epoch = *iter;
        epoch->status++;
        waiting_set.erase(epoch);
        running_set.emplace(epoch);
      } else {
        LOG(ERROR) << "Mark error";
      }
    }
  };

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

  // {"", ...} for nan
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
        pipeline.Mark(runnable);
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
