#pragma once
#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <set>
#include <unordered_map>

#include <asio.hpp>

#include "gsched/config/config.h"
#include "gsched/support/logging.h"

namespace gsched {

class PipelineScheduler {
  struct EpochDesc {
    const SchedulerConfig::PipelineEntry::EpochEntry *epoch;
    std::set<EpochDesc *> deps;
    std::set<EpochDesc *> rdeps;

    std::size_t fidx{0};
    std::size_t eidx{0};

    bool ready{false};
  };

  asio::io_context &ctx_;

  std::string name_;
  std::size_t period_;
  std::vector<SchedulerConfig::PipelineEntry::EpochEntry> epochs_;

  std::vector<EpochDesc> descs_;
  std::unordered_map<std::string, EpochDesc *> node2desc_;

  std::function<void(std::string)> tcb_;

  void InitDescs() {
    std::transform(epochs_.begin(), epochs_.end(), std::back_inserter(descs_),
                   [](SchedulerConfig::PipelineEntry::EpochEntry &entry) {
                     return EpochDesc{&entry};
                   });

    // setup node2desc
    for (auto &desc : descs_) {
      node2desc_[desc.epoch->node] = &desc;
    }
    // setup deps & rdeps
    for (auto &desc : descs_) {
      for (auto &dep : desc.epoch->deps) {
        EpochDesc *desc_dep = node2desc_[dep];
        desc.deps.insert(desc_dep);
        desc_dep->rdeps.insert(&desc);
      }
    }
  }

public:
  template <typename F>
  PipelineScheduler(asio::io_context &ctx, std::string name,
                    SchedulerConfig::PipelineEntry entry, F &&tcb)
      : ctx_(ctx), name_(std::move(name)), period_(entry.period),
        epochs_(entry.epochs), tcb_(std::forward<F>(tcb)) {
    InitDescs();
  }

  void OnAskRun(EpochDesc *desc) {
    if (desc->fidx < desc->epoch->frame) {
      if (desc->fidx || std::all_of(desc->deps.begin(), desc->deps.end(),
                                    [desc](EpochDesc *dep) {
                                      return dep->eidx > desc->eidx ||
                                             (dep->eidx == desc->eidx &&
                                              dep->ready && dep->fidx &&
                                              dep->epoch->frame);
                                    })) {
        desc->ready = false;
        desc->fidx++;
        tcb_(desc->epoch->node);
      }
    } else {
      for (EpochDesc *dep : desc->deps) {
        OnAskRun(dep);
      }
      if (std::all_of(desc->rdeps.begin(), desc->rdeps.end(),
                      [desc](EpochDesc *rdep) {
                        return rdep->eidx > desc->eidx ||
                               (rdep->eidx == desc->eidx && rdep->ready &&
                                rdep->fidx == rdep->epoch->frame);
                      })) {
        desc->eidx++;
        desc->fidx = 0;
        OnAskRun(desc);
      } else {
        for (EpochDesc *rdep : desc->rdeps) {
          if (rdep->ready && !rdep->fidx) {
            OnAskRun(rdep);
          }
        }
      }
    }
  }
  void OnAskRun(std::string node) {
    EpochDesc *desc = node2desc_[node];
    desc->ready = true;
    OnAskRun(desc);
  }
};

class SchedulerPolicy {
  asio::io_context &ctx_;

  AppConfig cfg_;
  std::vector<PipelineScheduler> schedulers_;
  std::unordered_map<std::string, std::size_t> node2scheduler_;

  std::function<void(std::string)> tcb_;

  void InitPipelineScheduler() {
    for (auto &&item : cfg_.sche_cfg.pipelines) {
      for (auto &&entry : item.second.epochs) {
        node2scheduler_[entry.node] = schedulers_.size();
      }
      schedulers_.emplace_back(
          ctx_, item.first, item.second,
          [this](std::string node) { tcb_(std::move(node)); });
    }
  }

public:
  template <typename F>
  SchedulerPolicy(asio::io_context &ctx, AppConfig cfg, F &&cb)
      : ctx_(ctx), cfg_(std::move(cfg)), tcb_(std::forward<F>(cb)) {
    InitPipelineScheduler();
  }

  void OnAskRun(std::string node) {
    schedulers_[node2scheduler_.at(node)].OnAskRun(node);
  }
};

} // namespace gsched
