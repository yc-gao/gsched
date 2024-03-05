#include "Component.h"

#include "gsched/logging.h"
#include "gsched/utils/ShmUtils.h"
#include "gsched/ComponentRegistry.h"

namespace {
struct ShmHead {
  std::int64_t frame;
  char channel[64];
  std::uint64_t size;
  std::uint64_t prev;
};

struct ShmArea {
  std::uint64_t size;
  std::uint64_t head;
  char buf[];

  ShmHead *CurrentHead() {
    if (!head) {
      return nullptr;
    }
    return reinterpret_cast<ShmHead *>(buf + head - sizeof(ShmHead));
  }

  ShmHead *PrevHead(ShmHead *head) {
    if (!head->prev) {
      return nullptr;
    }
    return reinterpret_cast<ShmHead *>((char *)buf + head->prev -
                                       sizeof(ShmHead));
  }
};

} // namespace
namespace gsched {

class Component::ComponentImpl {
  Component *comp_;
  gsched::AppConfig cfg_;
  gsched::NodeConfig node_;

  std::int64_t frame_{0};

  std::shared_ptr<void> buf_;
  // WARNING: unsupport multi node to one channel
  std::unordered_map<std::string, std::shared_ptr<void>> channel2buf_;
  std::unordered_map<std::string, std::string> channel2src_;

public:
  ComponentImpl(Component *comp) : comp_(comp) {}

  void Init(gsched::AppConfig cfg, gsched::NodeConfig node_cfg) {
    cfg_ = std::move(cfg);
    node_ = std::move(node_cfg);
    if (node_.buf_size) {
      std::string ident = "gsched-" + node_.node;
      buf_ = util::ShmUtil::Create(
          ident.c_str(),
          node_.buf_size + sizeof(ShmHead) * 30); // WARNING: 30 for enough
      GSCHED_CHECK(buf_);
      ShmArea *area = reinterpret_cast<ShmArea *>(buf_.get());
      area->size = node_.buf_size - sizeof(ShmArea);
      area->head = 0;
    }
  }
  void Init1() {
    for (const auto &conn : cfg_.conns) {
      if (std::find_if(conn.dsts.begin(), conn.dsts.end(),
                       [this](const auto &item) {
                         return node_.node == item;
                       }) != conn.dsts.end() &&
          !channel2buf_.count(conn.channel)) {
        auto iter = std::find_if(
            cfg_.nodes.begin(), cfg_.nodes.end(),
            [&conn](const auto &item) { return item.node == conn.src; });
        GSCHED_CHECK(iter != cfg_.nodes.end());
        std::string ident = "gsched-" + iter->node;
        auto buf = util::ShmUtil::Attach(ident.c_str(),
                                         iter->buf_size + sizeof(ShmHead) * 30,
                                         true); // WARNING: 30 for enough
        GSCHED_CHECK(buf);
        channel2buf_.emplace(conn.channel, std::move(buf));
        channel2src_.emplace(conn.channel, iter->node);
      }
    }
  }

  const std::unordered_map<std::string, std::string> &Params() const {
    return node_.params;
  }
  const std::string &Param(const std::string &key) const {
    return Params().at(key);
  }
  std::string Param(const std::string &key, std::string def) const {
    auto iter = Params().find(key);
    if (iter != Params().end()) {
      return iter->second;
    } else {
      return def;
    }
  }

  void *Prepare(std::size_t size) {
    ShmArea *area = reinterpret_cast<ShmArea *>(buf_.get());
    GSCHED_CHECK(area && area->size >= size * 30)
        << "area: " << area << ", size: " << area->size
        << ", alloc: " << size; // WARNING: 30 maybe adjust
    auto msg_size = size + sizeof(ShmHead);
    if (area->size >= area->head + msg_size) {
      return area->buf + area->head;
    } else {
      return area->buf;
    }
  }
  void Commit(const std::string &channel, std::size_t size) {
    GSCHED_CHECK(sizeof(ShmHead::channel) >= channel.size() + 1);
    ShmArea *area = reinterpret_cast<ShmArea *>(buf_.get());
    void *buf = Prepare(size);
    ShmHead *head = reinterpret_cast<ShmHead *>((char *)buf + size);
    head->frame = frame_;
    strncpy(head->channel, channel.c_str(), sizeof(ShmHead::channel));
    head->size = size;
    head->prev = area->head;
    area->head = (char *)(head + 1) - area->buf;
  }
  bool Fetch(const std::string &channel, const void **addr, std::size_t *size) {
    // WARNING: error when no node
    auto iter = channel2src_.find(channel);
    if (iter == channel2src_.end()) {
      GSCHED_ERROR << "can not find node provide " << channel;
      return false;
    }
    const std::string &node = iter->second;
    std::int64_t rframe = frame_; // WARNING: same frame data
    if (node_.refs.size()) {
      auto &sync = node_.refs[frame_ % node_.refs.size()];
      auto iter = sync.find(node);
      if (iter != sync.end()) {
        rframe = (frame_ - iter->second.off) / iter->second.factor *
                     iter->second.pfactor +
                 iter->second.poff;
      }
    }
    ShmArea *area = reinterpret_cast<ShmArea *>(channel2buf_.at(channel).get());
    ShmHead *head = area->CurrentHead();
    while (head) {
      if (rframe == head->frame) {
        if (!strcmp(head->channel, channel.c_str())) {
          *addr = (void *)((char *)head - head->size);
          *size = head->size;
          return true;
        } else {
          head = area->PrevHead(head);
        }
      } else if (rframe < head->frame) {
        head = area->PrevHead(head);
      } else {
        break;
      }
    }
    return false;
  }

  void PreProc() {}
  void PostProc() { frame_++; }
};

Component::~Component() = default;
Component::Component() : impl_(new ComponentImpl(this)) {}

void Component::Init(gsched::AppConfig cfg, gsched::NodeConfig node_cfg) {
  impl_->Init(std::move(cfg), std::move(node_cfg));
}
void Component::Init1() { impl_->Init1(); }

const std::unordered_map<std::string, std::string> &Component::Params() const {
  return impl_->Params();
}
const std::string &Component::Param(const std::string &key) const {
  return impl_->Param(key);
}
std::string Component::Param(const std::string &key, std::string def) const {
  return impl_->Param(key, std::move(def));
}

void *Component::Prepare(std::size_t size) { return impl_->Prepare(size); }
void Component::Commit(const std::string &channel, std::size_t size) {
  impl_->Commit(channel, size);
}
bool Component::Fetch(const std::string &channel, const void **addr,
                      std::size_t *size) {
  return impl_->Fetch(channel, addr, size);
}

void Component::PreProc() { impl_->PreProc(); }
void Component::PostProc() { impl_->PostProc(); }

ComponentRegister::~ComponentRegister() {
  ComponentRegistry::Instance()->UnRegisterComponent(name_);
}

ComponentRegister::ComponentRegister(
    std::string name, std::function<std::unique_ptr<Component>()> creator)
    : name_(std::move(name)) {
  ComponentRegistry::Instance()->RegisterComponent(name_, std::move(creator));
}
} // namespace gsched
