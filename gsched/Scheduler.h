#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "asio/io_context.hpp"
#include "asio/local/stream_protocol.hpp"
#include "asio/steady_timer.hpp"

#include "AppConfig.h"
#include "com/IOBase.h"
#include "common.h"
#include "gsched/Component.h"
#include "gsched/com/IOComponent.h"
#include "logging.h"

namespace gsched {

template <typename Protocol>
class SchedulerEndpoint
    : public com::IOBase<Protocol, SchedulerEndpoint<Protocol>> {
  using base_type = com::IOBase<Protocol, SchedulerEndpoint<Protocol>>;
  using self_type = SchedulerEndpoint<Protocol>;

  struct Packet {
    enum Type { NONE, CONNECT, DISCONNECT, OK, ASKRUN, BARRIER };
    Type type;
    union {
      char node[128];
      bool reply;
    };
  };

  std::deque<std::unique_ptr<Packet>> ppools_;

  Packet rpacket_;
  std::deque<std::unique_ptr<Packet>> wpacket_;

  std::function<void(const std::string &)> connect_cb_;
  std::function<void()> disconnect_cb_;
  std::function<void()> ok_cb_;
  std::function<void()> askrun_cb_;
  std::function<void(bool)> barrier_cb;

  bool closed_{false};

public:
  using base_type::base_type;

  using base_type::DoRecv;
  using base_type::DoSend;
  using base_type::Socket;

  void StartRecv() {
    DoRecv(&rpacket_, sizeof(rpacket_), [this]() {
      switch (rpacket_.type) {
      case Packet::CONNECT:
        connect_cb_(std::string(rpacket_.node));
        StartRecv();
        break;
      case Packet::DISCONNECT:
        disconnect_cb_();
        break;
      case Packet::OK:
        ok_cb_();
        StartRecv();
        break;
      case Packet::ASKRUN:
        askrun_cb_();
        StartRecv();
        break;
      case Packet::BARRIER:
        barrier_cb(rpacket_.reply);
        StartRecv();
        break;
      default:
        GSCHED_CHECK(false) << "unknown type: " << rpacket_.type;
        break;
      }
    });
  }
  void StartSend() {
    GSCHED_CHECK(wpacket_.size()) << "broken send buffer";
    const Packet *packet = wpacket_.front().get();
    DoSend(packet, sizeof(*packet), [this]() {
      ppools_.emplace_back(std::move(wpacket_.front()));
      wpacket_.pop_front();
      if (wpacket_.size()) {
        StartSend();
      }
    });
  }

  void OnConnect(std::function<void(const std::string &)> cb =
                     std::function<void(const std::string &)>()) {
    GSCHED_CHECK(!connect_cb_ || !cb) << "overwrite callback";
    connect_cb_ = std::move(cb);
  }
  void OnDisconnect(std::function<void()> cb = std::function<void()>()) {
    GSCHED_CHECK(!disconnect_cb_ || !cb) << "overwrite callback";
    disconnect_cb_ = std::move(cb);
  }
  void OnAskRun(std::function<void()> cb = std::function<void()>()) {
    GSCHED_CHECK(!askrun_cb_ || !cb) << "overwrite callback";
    askrun_cb_ = std::move(cb);
  }
  void OnOk(std::function<void()> cb = std::function<void()>()) {
    GSCHED_CHECK(!ok_cb_ || !cb) << "overwrite callback";
    ok_cb_ = std::move(cb);
  }
  void OnBarrier(std::function<void(bool)> cb = std::function<void(bool)>()) {
    GSCHED_CHECK(!barrier_cb || !cb) << "overwrite callback";
    barrier_cb = std::move(cb);
  }

  std::unique_ptr<Packet> GetPacket() {
    if (ppools_.size()) {
      auto tmp = std::move(ppools_.front());
      ppools_.pop_front();
      return tmp;
    }
    return std::make_unique<Packet>();
  }
  void SendRaw(const void *data, std::size_t size) {
    GSCHED_CHECK(!closed_) << "send data on closed endpoint";
    auto packet = GetPacket();
    std::memcpy(packet.get(), data, size);
    wpacket_.emplace_back(std::move(packet));
    if (wpacket_.size() == 1) {
      StartSend();
    }
  }
  void SendConnect(const std::string &node) {
    GSCHED_CHECK(node.size() <= sizeof(Packet::node) - 1)
        << "node size overflow";
    Packet packet{Packet::CONNECT};
    std::memcpy(packet.node, node.data(), node.size());
    packet.node[node.size()] = '\0';
    SendRaw(&packet, sizeof(packet));
  }
  void SendDisconnect() {
    Packet packet{Packet::DISCONNECT};
    SendRaw(&packet, sizeof(packet));
  }
  void SendAskRun() {
    Packet packet{Packet::ASKRUN};
    SendRaw(&packet, sizeof(packet));
  }
  void SendOk() {
    Packet packet{Packet::OK};
    SendRaw(&packet, sizeof(packet));
  }
  void SendBarrier(bool reply = false) {
    Packet packet{Packet::BARRIER};
    packet.reply = reply;
    SendRaw(&packet, sizeof(packet));
  }
  template <typename F> void Barrier(F &&cb) {
    OnBarrier();
    OnBarrier([this, cb = std::forward<F>(cb)](bool reply) mutable {
      GSCHED_CHECK(reply) << "recv unexcepted unreply barrier";
      closed_ = false;
      cb();
    });
    SendBarrier();
    closed_ = true;
  }
  void Close() {
    SendDisconnect();
    closed_ = true;
  }
};

class SchedulerPolicy {
  class PipelineScheduler {
    struct EpochDesc {
      const SchedulerConfig::PipelineEntry::EpochEntry *epoch;
      std::set<EpochDesc *> deps;
      std::set<EpochDesc *> rdeps;

      int fidx{0};
      bool ready{false};
    };

    asio::io_context &ctx_;
    asio::steady_timer timer_;

    SchedulerConfig::PipelineEntry pipeline_;
    std::uint64_t period_;

    std::vector<EpochDesc> descs_;
    std::unordered_map<std::string, EpochDesc *> node2desc_;

    std::uint64_t pipeline_tm{0};

    std::function<void(const std::string &)> run_cb_;
    std::function<void(const std::string &)> stop_cb_;

    bool running_{true};

  public:
    PipelineScheduler(asio::io_context &ctx,
                      SchedulerConfig::PipelineEntry pipeline)
        : ctx_(ctx), timer_(ctx_), pipeline_(std::move(pipeline)),
          period_(pipeline_.period) {
      // setup descs_
      std::transform(pipeline_.epochs.begin(), pipeline_.epochs.end(),
                     std::back_inserter(descs_),
                     [](const auto &epoch) { return EpochDesc{&epoch}; });
      // setup node2desc_
      for (auto &desc : descs_) {
        node2desc_.emplace(desc.epoch->node, &desc);
      }
      // setup deps
      for (auto &desc : descs_) {
        for (auto &dep : desc.epoch->deps) {
          desc.deps.insert(node2desc_.at(dep));
          node2desc_.at(dep)->rdeps.insert(&desc);
        }
      }
    }

    bool AskRun(EpochDesc *desc) {
      bool flag = false;
      if (desc->fidx == 1) {
        for (EpochDesc *rdep : desc->rdeps) {
          if (rdep->ready) {
            flag = AskRun(rdep) || flag;
          }
        }
      }

      if (desc->fidx < desc->epoch->frame) {
        if (desc->fidx || std::all_of(desc->deps.begin(), desc->deps.end(),
                                      [](EpochDesc *dep) {
                                        if (dep->ready) {
                                          return dep->fidx >= 1;
                                        }
                                        return dep->fidx > 1;
                                      })) {
          desc->ready = false;
          desc->fidx++;
          run_cb_(desc->epoch->node);
          flag = true;
        }
      }
      return flag;
    }

    void AskRun(const std::string &node) {
      EpochDesc *desc = node2desc_.at(node);
      GSCHED_CHECK(!desc->ready);
      desc->ready = true;
      if (!AskRun(desc)) {
        if (std::all_of(descs_.begin(), descs_.end(), [](EpochDesc &desc) {
              return desc.ready && desc.fidx == desc.epoch->frame;
            })) {
          if (running_) {
            auto cur = std::chrono::duration_cast<std::chrono::nanoseconds>(
                           std::chrono::steady_clock::now().time_since_epoch())
                           .count();
            if ((cur - pipeline_tm) < period_) {
              timer_.expires_after(
                  std::chrono::nanoseconds(period_ - cur + pipeline_tm));
              timer_.async_wait([this](const asio::error_code &ec) {
                GSCHED_CHECK(!ec) << "timer wait error: " << ec.message();
                pipeline_tm =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count();
                Restart();
              });
            } else {
              pipeline_tm = cur;
              Restart();
            }
          } else {
            for (auto &desc : descs_) {
              stop_cb_(desc.epoch->node);
            }
          }
        }
      }
    }

    void Restart() {
      for (auto &desc : descs_) {
        desc.fidx = 0;
      }
      for (auto &desc : descs_) {
        AskRun(&desc);
      }
    }

    template <typename F> void OnRun(F &&f) { run_cb_ = std::forward<F>(f); }
    template <typename F> void OnStop(F &&f) { stop_cb_ = std::forward<F>(f); }

    void Stop() { running_ = false; }
  };

  asio::io_context &ctx_;
  AppConfig cfg_;

  std::vector<PipelineScheduler> schedulers_;
  std::unordered_map<std::string, std::size_t> node2scheduler_;

  std::function<void(const std::string &)> run_cb_;
  std::function<void(const std::string &)> stop_cb_;

public:
  SchedulerPolicy(asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), cfg_(std::move(cfg)) {
    for (auto &pipeline : cfg_.schedule.pipelines) {
      for (auto &epoch : pipeline.epochs) {
        node2scheduler_[epoch.node] = schedulers_.size();
      }
      schedulers_.emplace_back(ctx_, pipeline);
      schedulers_.back().OnRun(
          [this](const std::string &node) { run_cb_(node); });
      schedulers_.back().OnStop(
          [this](const std::string &node) { stop_cb_(node); });
    }
  }

  template <typename F> void OnRun(F &&f) { run_cb_ = std::forward<F>(f); }
  template <typename F> void OnStop(F &&f) { stop_cb_ = std::forward<F>(f); }

  void AskRun(const std::string &node) {
    schedulers_[node2scheduler_.at(node)].AskRun(node);
  }
  void Stop() {
    for (auto &scheduler : schedulers_) {
      scheduler.Stop();
    }
  }
};

class Scheduler {
  using Protocol = asio::local::stream_protocol;
  using Endpoint = SchedulerEndpoint<Protocol>;

  asio::io_context &ctx_;
  Protocol::acceptor acceptor_;

  AppConfig cfg_;
  SchedulerPolicy policy_;

  std::unordered_map<std::string, std::shared_ptr<Endpoint>> node2endpoint_;

  int barrier_counter_{0};

public:
  Scheduler(asio::io_context &ctx, AppConfig cfg)
      : ctx_(ctx), acceptor_(ctx_, GSCHED_SERVER_PATH), cfg_(std::move(cfg)),
        policy_(ctx_, cfg_) {
    policy_.OnRun([this](const std::string &node) {
      GSCHED_DINFO << "[master] launch " << node;
      node2endpoint_.at(node)->SendOk();
    });
    policy_.OnStop([this](const std::string &node) {
      auto endpoint = node2endpoint_.at(node);
      node2endpoint_.erase(node);
      endpoint->OnDisconnect([] {});
      endpoint->Close();
    });
    DoAccept();
  }
  void DoAccept(int c = 0) {
    if (c >= cfg_.nodes.size()) {
      return;
    }
    acceptor_.async_accept([this, c](const asio::error_code &ec,
                                     typename Protocol::socket peer) {
      GSCHED_CHECK(!ec) << "scheduler accept error: " << ec.message();

      auto endpoint = Endpoint::Create(std::move(peer));
      endpoint->OnConnect([this, endpoint = endpoint.get()](std::string node) {
        HandleConnect(std::move(node), endpoint);
      });

      endpoint->StartRecv();
      DoAccept(c + 1);
    });
  }

  void HandleConnect(std::string node, Endpoint *endpoint) {
    GSCHED_CHECK(!node2endpoint_.count(node));
    node2endpoint_.emplace(node, endpoint->shared_from_this());

    endpoint->OnBarrier(
        [this, endpoint](bool reply) { HandleBarrier(endpoint, reply); });
    endpoint->OnAskRun([this, node]() {
      GSCHED_DINFO << "[master] recv askrun from " << node;
      policy_.AskRun(node);
    });
  }

  void HandleBarrier(Endpoint *endpoint, bool reply) {
    GSCHED_CHECK(!reply);
    if (++barrier_counter_ == cfg_.nodes.size()) {
      barrier_counter_ = 0;
      GSCHED_CHECK(cfg_.nodes.size() == node2endpoint_.size());
      for (auto &item : node2endpoint_) {
        item.second->SendBarrier(true);
      }
    }
  }

  void Stop() { policy_.Stop(); }
};

class SchedulerClient {
  using Protocol = asio::local::stream_protocol;
  using Endpoint = SchedulerEndpoint<Protocol>;

  asio::io_context &ctx_;
  asio::steady_timer timer_;

  NodeConfig node_cfg_;
  std::vector<ConnConfig> conns_cfg_;

  std::unique_ptr<Component> comp_;

public:
  SchedulerClient(asio::io_context &ctx, NodeConfig node_cfg,
                  std::vector<ConnConfig> conns_cfg)
      : ctx_(ctx), timer_(ctx_), node_cfg_(std::move(node_cfg)),
        conns_cfg_(std::move(conns_cfg)),
        comp_(ComponentRegistry::Instance().CreateComponent(
            node_cfg_.library, node_cfg_.component)) {
    DoConnect();
  }
  void DoConnect(int c = 0) {
    GSCHED_CHECK(c <= 100) << node_cfg_.node << " connect to master timeout";
    auto endpoint = Endpoint::Create(Protocol::socket(ctx_));
    endpoint->Socket().async_connect(
        GSCHED_SERVER_PATH, [this, c, endpoint](const asio::error_code &ec) {
          if (!ec) {
            endpoint->SendConnect(node_cfg_.node);
            endpoint->Barrier(
                [this, endpoint = endpoint.get()]() { DoInit(endpoint); });
            endpoint->StartRecv();
          } else {
            timer_.expires_after(std::chrono::milliseconds(100));
            timer_.async_wait([this, c, endpoint](const asio::error_code &ec) {
              GSCHED_CHECK(!ec) << "timer wait error: " << ec.message();
              DoConnect(c + 1);
            });
          }
        });
  }
  void DoInit(Endpoint *endpoint) {
    if (IOComponent *iocomp = dynamic_cast<IOComponent *>(comp_.get())) {
      iocomp->Init(ctx_, node_cfg_, conns_cfg_, [this, endpoint]() {
        endpoint->Barrier([this, endpoint]() { DoRun(endpoint); });
      });
    } else {
      endpoint->Barrier([this, endpoint]() { DoRun(endpoint); });
    }
  }
  void DoRun(Endpoint *endpoint) {
    if (IOComponent *iocomp = dynamic_cast<IOComponent *>(comp_.get())) {
      endpoint->OnDisconnect([iocomp, endpoint]() {
        iocomp->Stop();
        endpoint->Close();
      });
    } else {
      endpoint->OnDisconnect([endpoint]() { endpoint->Close(); });
    }
    endpoint->OnOk([this, endpoint]() { HandleRun(endpoint); });
    endpoint->SendAskRun();
  }
  void HandleRun(Endpoint *endpoint) {
    GSCHED_DINFO << node_cfg_.node << " prepare run";
    if (IOComponent *iocomp = dynamic_cast<IOComponent *>(comp_.get())) {
      iocomp->Sync([this, endpoint, iocomp]() {
        GSCHED_DINFO << node_cfg_.node << " start run";
        iocomp->RunOnce();
        GSCHED_DINFO << node_cfg_.node << " end run";
        endpoint->SendAskRun();
      });
    } else {
      GSCHED_DINFO << node_cfg_.node << " start run";
      comp_->RunOnce();
      GSCHED_DINFO << node_cfg_.node << " end run";
      endpoint->SendAskRun();
    }
  }
};

} // namespace gsched
