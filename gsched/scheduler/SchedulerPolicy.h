#pragma once
#include <chrono>
#include <functional>
#include <iostream>
#include <unordered_map>

#include <asio.hpp>

#include "gsched/config/config.h"
#include "gsched/support/logging.h"

namespace gsched {

class PipelineScheduler {
  struct EpochDesc {
    std::string node;
    std::size_t frame;
    std::size_t wcet;
    std::vector<std::string> deps;
  };

  asio::io_context &ctx_;

  std::string name_;
  std::size_t period_;
  std::vector<SchedulerConfig::PipelineEntry::EpochEntry> epochs_;

  std::function<void(std::string)> tcb_;

  void InitEpochDescs(
      const std::vector<SchedulerConfig::PipelineEntry::EpochEntry> &epochs) {}

public:
  template <typename F>
  PipelineScheduler(asio::io_context &ctx, std::string name,
                    SchedulerConfig::PipelineEntry entry, F &&tcb)
      : ctx_(ctx), name_(std::move(name)), period_(entry.period),
        epochs_(entry.epochs), tcb_(std::forward<F>(tcb)) {}

  void OnAskRun(std::string node) { tcb_(std::move(node)); }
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
