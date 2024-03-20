#include "ComponentImpl.h"

#include <limits>
#include <string>

#include "gsched/logging.h"
#include "gsched/utils/ShmUtils.h"

namespace {

struct ShmItem {
  char channel[64];
  std::int64_t frame;
  std::uint64_t next;
  std::uint64_t prev;
  std::uint64_t size;
  char data[];
};

struct ShmArea {
  std::uint64_t head;
  std::uint64_t tail;
  std::uint64_t capacity;
  char data[];

  ShmArea(std::uint64_t capacity)
      : head(sizeof(ShmItem)), tail(0), capacity(capacity) {
    reinterpret_cast<ShmItem *>(data + tail)->next = head;
    reinterpret_cast<ShmItem *>(data + tail)->frame = 0;
    reinterpret_cast<ShmItem *>(data + head)->prev = tail;
    reinterpret_cast<ShmItem *>(data + head)->frame =
        std::numeric_limits<std::int64_t>::max();
  }
  static ShmArea *Init(void *buf, std::size_t size) {
    return new (buf) ShmArea(size - sizeof(ShmArea));
  }

  void *Prepare(std::size_t size) {
    if (head >= tail) {
      if ((capacity - head - sizeof(ShmItem)) >= (size + sizeof(ShmItem))) {
        return data + head + sizeof(ShmItem);
      }
      if (tail >= (size + 2 * sizeof(ShmItem))) {
        return data + sizeof(ShmItem);
      }
      return nullptr;
    } else {
      if ((tail - head - sizeof(ShmItem)) >= (size + sizeof(ShmItem))) {
        return data + head + sizeof(ShmItem);
      }
      return nullptr;
    }
  }
  bool Commit(const std::string &channel, std::int64_t frame,
              std::size_t size) {
    ShmItem *item = ((ShmItem *)Prepare(size)) - 1;
    ShmItem *prev_head = reinterpret_cast<ShmItem *>((char *)data + head);
    ShmItem *next_head =
        reinterpret_cast<ShmItem *>((char *)item + sizeof(ShmItem) + size);

    if (channel.size() >= (sizeof(ShmItem::channel) - 1)) {
      return false;
    }
    strncpy(item->channel, channel.c_str(), sizeof(ShmItem::channel));
    item->frame = frame;

    item->prev = prev_head->prev;
    item->next = (char *)next_head - data;

    item->size = size;

    reinterpret_cast<ShmItem *>(data + prev_head->prev)->next =
        (char *)item - data;
    next_head->prev = (char *)item - data;
    next_head->frame = std::numeric_limits<std::int64_t>::max();
    head = (char *)next_head - data;
    return true;
  }

  struct ShmIterator {
    using iterator_category = std::bidirectional_iterator_tag;
    using difference_type = std::size_t;
    using value_type = ShmItem;
    using pointer = ShmItem *;
    using reference = ShmItem &;

    char *base;
    std::uint64_t pos;

    ShmIterator(char *base, std::uint64_t pos) : base(base), pos(pos) {}

    ShmItem *operator->() { return reinterpret_cast<ShmItem *>(base + pos); }
    const ShmItem *operator->() const {
      return reinterpret_cast<ShmItem *>(base + pos);
    }
    ShmItem &operator*() { return *reinterpret_cast<ShmItem *>(base + pos); }
    const ShmItem &operator*() const {
      return *reinterpret_cast<ShmItem *>(base + pos);
    }

    bool operator==(const ShmIterator &other) const {
      return base == other.base && pos == other.pos;
    }
    bool operator!=(const ShmIterator &other) const {
      return !(*this == other);
    }

    ShmIterator &operator++() {
      pos = reinterpret_cast<ShmItem *>(base + pos)->next;
      return *this;
    }
    ShmIterator operator++(int) {
      auto tmp = *this;
      ++(*this);
      return tmp;
    }
    ShmIterator &operator--() {
      pos = reinterpret_cast<ShmItem *>(base + pos)->prev;
      return *this;
    }
    ShmIterator operator--(int) {
      auto tmp = *this;
      --(*this);
      return tmp;
    }
  };

  ShmIterator begin() { return ShmIterator{data, tail}; }
  ShmIterator end() { return ShmIterator{data, head}; }

  void erase(ShmIterator iter) {
    if (iter.pos == head) {
      head = std::prev(iter).pos;
      return;
    }
    if (iter.pos == tail) {
      tail = std::next(iter).pos;
      return;
    }
    std::prev(iter)->next = std::next(iter).pos;
    std::next(iter)->prev = std::prev(iter).pos;
  }
};

} // namespace

namespace gsched {
void Component::ComponentImpl::Init(gsched::AppConfig cfg,
                                    gsched::NodeConfig node_cfg) {
  cfg_ = std::move(cfg);
  node_ = std::move(node_cfg);
  if (node_.buf_size) {
    buf_ = util::ShmAttach<>("gsched-" + node_.node, node_.buf_size);
    if (!buf_) {
      GSCHED_ERROR << "[gsched-loader] attach shm failed, node: " << node_.node
                   << ", buf size: " << node_.buf_size;
    } else {
      ShmArea::Init(buf_.get(), node_.buf_size); // TODO: prevent optimized out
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
        GSCHED_ERROR << "[gsched-loader] can not map output buf for "
                     << conn.src;
      } else {
        auto buf = util::ShmAttach<>("gsched-" + iter->node, iter->buf_size);
        if (!buf) {
          GSCHED_ERROR << "[gsched-loader] attach shm failed, src: "
                       << iter->node << ", buf size: " << iter->buf_size;
        } else {
          node2buf_.emplace(conn.src, std::move(buf));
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
  ShmArea *area = reinterpret_cast<ShmArea *>(buf_.get());
  return area->Prepare(size);
}
bool Component::ComponentImpl::Commit(const std::string &channel,
                                      std::size_t size) {
  ShmArea *area = reinterpret_cast<ShmArea *>(buf_.get());
  return area->Commit(channel, frame_, size);
}
bool Component::ComponentImpl::Fetch(const std::string &channel,
                                     const void **addr, std::size_t *size) {
  auto iter = channel2node_.find(channel);
  if (iter == channel2node_.end()) {
    GSCHED_ERROR << "[gsched-loader] can not find channel " << channel;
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
  ShmArea *area = nullptr;
  {
    auto iter = node2buf_.find(node);
    if (iter == node2buf_.end()) {
      GSCHED_ERROR << "[gsched-loader] can not find msg shm, src" << node;
      return false;
    }
    area = reinterpret_cast<ShmArea *>(iter->second.get());
  }

  for (auto beg = area->end(), end = area->begin(); beg != end; --beg) {
    if (rframe == beg->frame && channel == beg->channel) {
      if (addr) {
        *addr = beg->data;
      }
      if (size) {
        *size = beg->size;
      }
      return true;
    } else if (rframe > beg->frame) {
      break;
    }
  }
  return false;
}

void Component::ComponentImpl::PreProc() {
  if (buf_) {
    ShmArea *area = reinterpret_cast<ShmArea *>(buf_.get());
    std::int64_t frame = frame_ - node_.keep_frame;
    for (auto beg = area->begin(), end = area->end(); beg != end;) {
      if (beg->frame < frame) {
        area->erase(beg++);
      } else {
        break;
      }
    }
  }
}
void Component::ComponentImpl::PostProc() { Commit("", 0); }

} // namespace gsched
