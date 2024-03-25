#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/steady_timer.hpp"

#include "AppConfig.h"
#include "logging.h"

namespace gsched {

class SchedulerPolicy {
  struct NodeContext {
    std::string node;
    std::uint64_t wcet;
    std::vector<std::map<std::string, NodeConfig::RefEntry>> refs;

    std::int64_t frame; // how many frames have done
    bool free;
  };

  asio::io_context *ctx_;
  const gsched::AppConfig cfg_;

  asio::steady_timer timer_;

  std::function<void(const std::string &, std::int64_t)> run_cb_;
  std::function<void(const std::string &)> stop_cb_;

  std::unordered_map<std::string, NodeContext> node2ctx_;
  std::function<void()> free_cb_;

  bool running_{true};

  void DoFree(const std::string &node) {
    auto &ctx = node2ctx_.at(node);
    ctx.free = true;
    ctx.frame++;
    if (free_cb_) {
      auto f = std::move(free_cb_);
      f();
    }
  }

  template <typename F>
  void DoRun(const std::vector<gsched::PipelineConfig::PipelineEntry> &entries,
             F &&f, std::uint64_t timestamp = 0, std::size_t idx = 0) {
    if (idx >= entries.size()) {
      f();
    } else {
      auto &task = entries[idx];
      if (timestamp < task.timestamp) {
        timer_.expires_after(
            std::chrono::nanoseconds(task.timestamp - timestamp));
        timer_.async_wait([this, &entries, f = std::forward<F>(f),
                           task_tm = task.timestamp,
                           idx](const asio::error_code &ec) mutable {
          GSCHED_CHECK(!ec) << ec.message();
          DoRun(entries, std::forward<F>(f), task_tm, idx);
        });
      } else {
        if (task.node.empty()) {
          DoRun(entries, std::forward<F>(f), timestamp, idx + 1);
        } else {
          auto &node_ctx = node2ctx_.at(task.node);
          if (node_ctx.free &&
              (node_ctx.refs.empty() ||
               std::all_of(
                   node_ctx.refs[node_ctx.frame % node_ctx.refs.size()].begin(),
                   node_ctx.refs[node_ctx.frame % node_ctx.refs.size()].end(),
                   [&](const auto &sync) {
                     return node2ctx_.at(sync.first).frame >
                            ((node_ctx.frame - sync.second.off) /
                                 sync.second.factor * sync.second.pfactor +
                             sync.second.poff);
                   }))) {
            run_cb_(node_ctx.node, node_ctx.frame);
            node_ctx.free = false;
            DoRun(entries, std::forward<F>(f), timestamp, idx + 1);
          } else {
            GSCHED_ERROR << node_ctx.node << " can not dispatch"
                         << ", free: " << node_ctx.free;
            free_cb_ = [this, &entries, f = std::forward<F>(f), timestamp,
                        idx]() mutable {
              DoRun(entries, std::move(f), timestamp, idx);
            };
          }
        }
      }
    }
  }

  void DoStartup() {
    DoRun(cfg_.pipeline.startup, [&]() {
      if (running_) {
        DoLoop();
      } else {
        DoShutdown();
      }
    });
  }
  void DoLoop() {
    DoRun(cfg_.pipeline.loop, [&]() {
      if (running_) {
        DoLoop();
      } else {
        DoShutdown();
      }
    });
  }
  void TryShutdown() {
    if (std::all_of(node2ctx_.begin(), node2ctx_.end(),
                    [](const auto &item) { return item.second.free; })) {
      for (auto &node : node2ctx_) {
        stop_cb_(node.first);
      }
    } else {
      free_cb_ = [this]() { TryShutdown(); };
    }
  }
  void DoShutdown() {
    DoRun(cfg_.pipeline.shutdown, [&]() { TryShutdown(); });
  }

public:
  SchedulerPolicy(asio::io_context *ctx, gsched::AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)), timer_(*ctx_) {}

  void Stop() { running_ = false; }

  void DoAskRun(const std::string &node) {
    if (node2ctx_.size() < cfg_.nodes.size()) {
      auto &node_cfg =
          *std::find_if(cfg_.nodes.begin(), cfg_.nodes.end(),
                        [&](const auto &item) { return item.node == node; });
      node2ctx_.emplace(
          node, NodeContext{node, node_cfg.wcet, node_cfg.refs, 0, true});
      if (node2ctx_.size() == cfg_.nodes.size()) {
        DoStartup();
      }
    } else {
      DoFree(node);
    }
  }

  template <typename F> void OnRun(F &&f) { run_cb_ = std::forward<F>(f); }
  template <typename F> void OnStop(F &&f) { stop_cb_ = std::forward<F>(f); }
};

} // namespace gsched
