#include "ComponentImpl.h"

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
  std::strncpy(msg->data, channel.c_str(), channel.size());
  msg->frame = frame_;
  msg->size = size;
  return buf_->commit(size + sizeof(Message));
}
bool Component::ComponentImpl::Fetch(const std::string &channel,
                                     const void **addr, std::size_t *size) {
  auto iter = channel2node_.find(channel);
  if (iter == channel2node_.end()) {
    GSCHED_ERROR << "[gsched-loader] can not find channel, channel:  " << channel;
    return false;
  }
  const std::string &node = iter->second;
  std::int64_t rframe = frame_;
  if (node_.refs.size()) {
    auto &ref = node_.refs[frame_ % node_.refs.size()];
    auto iter = ref.find(node);
    if (iter != ref.end()) {
      rframe = (frame_ - iter->second.off) / iter->second.factor *
                   iter->second.pfactor +
               iter->second.poff;
    }
  }
  util::ShmRingbuf *buf = nullptr;
  {
    auto iter = node2buf_.find(node);
    if (iter == node2buf_.end()) {
      GSCHED_ERROR << "[gsched-loader] can not find msg shm, src" << node;
      return false;
    }
    buf = iter->second.get();
  }

  for (auto beg = buf->rbegin(), end = buf->rend(); beg != end; ++beg) {
    Message *msg = beg->Addr<Message>();
    if (rframe == msg->frame && channel == msg->channel) {
      if (addr) {
        *addr = beg->data;
      }
      if (size) {
        *size = beg->size;
      }
      return true;
    } else if (rframe > msg->frame) {
      break;
    }
  }
  return false;
}
bool Component::ComponentImpl::FetchLast(const std::string &channel,
                                         const void **addr, std::size_t *size) {
  // TODO: impl
  (void)channel;
  (void)addr;
  (void)size;
  return false;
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
