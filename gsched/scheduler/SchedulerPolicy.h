#pragma once

#include <utility>

#include "asio/io_context.hpp"

#include "gsched/AppConfig.h"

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

  std::function<void(const std::string &)> tcb_;
  std::function<void(const std::string &)> scb_;

  bool running_{true};

  void InitDescs() {
    std::transform(epochs_.begin(), epochs_.end(), std::back_inserter(descs_),
                   [](SchedulerConfig::PipelineEntry::EpochEntry &entry) {
                     return EpochDesc{&entry};
                   });

    // setup node2desc
    std::transform(descs_.begin(), descs_.end(),
                   std::inserter(node2desc_, node2desc_.end()), [](auto &desc) {
                     return std::make_pair(desc.epoch->node, &desc);
                   });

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
  PipelineScheduler(asio::io_context &ctx,
                    const SchedulerConfig::PipelineEntry &pipeline)
      : ctx_(ctx), name_(pipeline.name), period_(pipeline.period),
        epochs_(pipeline.epochs) {
    InitDescs();
  }

  template <typename F> void OnAskrun(F &&cb) { tcb_ = std::forward<F>(cb); }
  template <typename F> void OnStop(F &&cb) { scb_ = std::forward<F>(cb); }

  void Stop() { running_ = false; }

  void Askrun(EpochDesc *desc) {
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
        Askrun(dep);
      }
      if (std::all_of(desc->rdeps.begin(), desc->rdeps.end(),
                      [desc](EpochDesc *rdep) {
                        return rdep->eidx > desc->eidx ||
                               (rdep->eidx == desc->eidx && rdep->ready &&
                                rdep->fidx == rdep->epoch->frame);
                      })) {
        if (running_) {
          desc->eidx++;
          desc->fidx = 0;
          Askrun(desc);
        } else {
          scb_(desc->epoch->node);
        }
      } else {
        for (EpochDesc *rdep : desc->rdeps) {
          if (rdep->ready && !rdep->fidx) {
            Askrun(rdep);
          }
        }
      }
    }
  }
  void Askrun(const std::string &node) {
    EpochDesc *desc = node2desc_[node];
    desc->ready = true;
    Askrun(desc);
  }
};

class SchedulerPolicy {
  asio::io_context &ctx_;

  AppConfig cfg_;
  std::vector<PipelineScheduler> schedulers_;
  std::unordered_map<std::string, std::size_t> node2scheduler_;

  std::function<void(const std::string &)> tcb_;
  std::function<void(const std::string &)> scb_;

  void InitPipelineScheduler() {
    for (auto &&pipeline : cfg_.sche.pipelines) {
      for (auto &&entry : pipeline.epochs) {
        node2scheduler_[entry.node] = schedulers_.size();
      }
      schedulers_.emplace_back(ctx_, pipeline);
      schedulers_.back().OnAskrun(
          [this](const std::string &node) { tcb_(node); });
      schedulers_.back().OnStop(
          [this](const std::string &node) { scb_(node); });
    }
  }

public:
  SchedulerPolicy(asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)) {
    InitPipelineScheduler();
  }

  template <typename F> void OnAskrun(F &&cb) { tcb_ = std::forward<F>(cb); }
  template <typename F> void OnStop(F &&cb) { scb_ = std::forward<F>(cb); }

  void Stop() {
    for (auto &sche : schedulers_) {
      sche.Stop();
    }
  }
  void Askrun(const std::string &node) {
    schedulers_[node2scheduler_.at(node)].Askrun(node);
  }
};

} // namespace gsched
