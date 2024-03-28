#include "ComponentImpl.h"

#include <algorithm>
#include <string>

#include "logging.h"
#include "utils/ShmUtils.h"

namespace {

struct Message {
  char channel[128];
  std::int64_t frame;
  std::uint64_t size;
  char data[];
};

}  // namespace

namespace gsched {
void Component::ComponentImpl::Init(gsched::AppConfig cfg,
                                    gsched::NodeConfig node_cfg) {
  cfg_ = std::move(cfg);
  node_ = std::move(node_cfg);
  for (auto &item : cfg_.pipeline) {
    if (item.node == node_.node) {
      refs_.emplace_back(item.ref);
    }
  }
  if (node_.buf_size) {
    auto shm = util::ShmAttach<>("gsched-" + node_.node, node_.buf_size);
    if (!shm) {
      GSCHED_ERROR << "[gsched-loader] attach shm failed, node: " << node_.node
                   << ", size: " << node_.buf_size;
    } else {
      buf_ = std::shared_ptr<util::ShmRingbuf>(
          util::ShmRingbuf::Init(shm.get(), node_.buf_size), [shm](auto) {});
    }
  }

  for (const auto &conn : cfg_.conns) {
    if (std::find(conn.dsts.begin(), conn.dsts.end(), node_.node) !=
            conn.dsts.end() &&
        !node2buf_.count(conn.src)) {
      auto iter = std::find_if(
          cfg_.nodes.begin(), cfg_.nodes.end(),
          [&conn](const auto &item) { return item.node == conn.src; });
      if (iter == cfg_.nodes.end()) {
        GSCHED_ERROR << "[gsched-loader] can not map input shm, node: "
                     << conn.src;
      } else {
        auto shm = util::ShmAttach<>("gsched-" + iter->node, iter->buf_size);
        if (!shm) {
          GSCHED_ERROR << "[gsched-loader] attach shm failed, src: "
                       << iter->node << ", buf size: " << iter->buf_size;
        } else {
          node2buf_.emplace(conn.src,
                            std::shared_ptr<util::ShmRingbuf>(
                                reinterpret_cast<util::ShmRingbuf *>(shm.get()),
                                [shm](void *) {}));
          channel2node_.emplace(conn.channel, iter->node);
        }
      }
    }
  }
}
void *Component::ComponentImpl::Prepare(std::size_t size) {
  if (!buf_) {
    GSCHED_ERROR << "[gsched-loader] prepare failed, no shm";
    return nullptr;
  }
  auto segment = buf_->prepare(size + sizeof(Message));
  if (!segment) {
    GSCHED_ERROR << "[gsched-loader] prepare failed, no enough space";
    return nullptr;
  }
  return segment->Addr<Message>()->data;
}
bool Component::ComponentImpl::Commit(const std::string &channel,
                                      std::size_t size) {
  void *addr = Prepare(size);
  if (!addr) {
    GSCHED_ERROR << "[gsched-loader] commit failed, no enough space";
    return false;
  }
  Message *msg = (Message *)((char *)addr - sizeof(Message));

  if (channel.size() > sizeof(Message::channel) + 1) {
    GSCHED_ERROR << "[gsched-loader] commit failed, channel to long";
    return false;
  }
  std::strncpy(msg->channel, channel.c_str(), channel.size());
  msg->frame = frame_;
  msg->size = size;
  return buf_->commit(size + sizeof(Message));
}
bool Component::ComponentImpl::Fetch(const std::string &channel,
                                     const void **addr, std::size_t *size) {
  auto iter = channel2node_.find(channel);
  if (iter == channel2node_.end()) {
    GSCHED_ERROR << "[gsched-loader] can not find channel, channel:  "
                 << channel;
    return false;
  }
  const std::string &node = iter->second;
  util::ShmRingbuf *buf = nullptr;
  {
    auto iter = node2buf_.find(node);
    if (iter == node2buf_.end()) {
      GSCHED_ERROR << "[gsched-loader] can not find msg shm, src" << node;
      return false;
    }
    buf = iter->second.get();
  }

  std::int64_t rframe = frame_;
  if (refs_.size()) {
    auto &ref = refs_[frame_ % refs_.size()];
    auto iter = ref.find(node);
    if (iter != ref.end()) {
      rframe = (frame_ - iter->second.off) / iter->second.factor *
                   iter->second.pfactor +
               iter->second.poff;
    }
  }

  for (auto beg = std::prev(buf->end()), end = buf->end(); beg != end; --beg) {
    Message *msg = beg->Addr<Message>();
    if (rframe == msg->frame && channel == msg->channel) {
      if (addr) {
        *addr = msg->data;
      }
      if (size) {
        *size = msg->size;
      }
      return true;
    } else if (rframe > msg->frame) {
      break;
    }
  }
  return false;
}
void Component::ComponentImpl::FetchAll(
    const std::string &channel,
    std::function<void(const void *, std::size_t)> cb) {
  auto iter = channel2node_.find(channel);
  if (iter == channel2node_.end()) {
    GSCHED_ERROR << "[gsched-loader] can not find channel, channel:  "
                 << channel;
    return;
  }
  const std::string &node = iter->second;
  util::ShmRingbuf *buf = nullptr;
  {
    auto iter = node2buf_.find(node);
    if (iter == node2buf_.end()) {
      GSCHED_ERROR << "[gsched-loader] can not find msg shm, src" << node;
      return;
    }
    buf = iter->second.get();
  }

  std::int64_t eframe = frame_;
  std::int64_t bframe = eframe - 1;
  if (refs_.size()) {
    auto &ref = refs_[frame_ % refs_.size()];
    auto iter = ref.find(node);
    if (iter != ref.end()) {
      eframe = (frame_ - iter->second.off) / iter->second.factor *
                   iter->second.pfactor +
               iter->second.poff;
      bframe = eframe - iter->second.limit;
    }
  }

  auto iter_end = std::prev(buf->end());
  while (iter_end != buf->end()) {
    const Message *msg = iter_end->template Addr<Message>();
    if (msg->frame == eframe) {
      break;
    }
    --iter_end;
  }
  auto iter_beg = iter_end;
  while (iter_beg != buf->end()) {
    const Message *msg = iter_beg->template Addr<Message>();
    if (msg->frame == bframe) {
      break;
    }
    --iter_beg;
  }
  for (auto iter = std::next(iter_beg); iter != buf->end(); ++iter) {
    const Message *msg = iter->template Addr<Message>();
    if (channel == msg->channel) {
      cb(msg->data, msg->size);
    }
    if (iter == iter_end) {
      break;
    }
  }
}

void Component::ComponentImpl::PreProc() {
  if (buf_) {
    std::int64_t frame = frame_ - node_.keep_frame;
    for (auto beg = buf_->begin(), end = buf_->end(); beg != end;) {
      Message *msg = beg->Addr<Message>();
      if (msg->frame < frame) {
        buf_->erase(beg++);
      } else {
        break;
      }
    }
  }
}
void Component::ComponentImpl::PostProc() {
  void *buf = Prepare(0);
  if (!buf) {
    GSCHED_ERROR << "[gsched-loader] post proc failed, unable to commit margin";
    return;
  }
  Commit("", 0);
}

}  // namespace gsched
