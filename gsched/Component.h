#pragma once
#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <unordered_map>

#include <dlfcn.h>

#include "gsched/AppConfig.h"
#include "gsched/common.h"
#include "gsched/logging.h"
#include "gsched/utils/ShmUtils.h"

namespace gsched {

class Component {
private:
  struct ShmArea {
    std::uint64_t size;
    std::uint64_t head;
    char buf[];
  };

  struct ShmEntry {
    std::uint64_t frame;
    char channel[64];
    std::uint64_t prev;
    std::uint64_t data;
    std::uint64_t size;
  };

  std::uint64_t frame_{0};

  gsched::AppConfig cfg_;
  gsched::NodeConfig node_;

  std::shared_ptr<void> buf_;
  std::unordered_map<std::string, std::shared_ptr<void>> node2buf_;

public:
  void Init(gsched::AppConfig cfg, gsched::NodeConfig node_cfg) {
    cfg_ = std::move(cfg);
    node_ = std::move(node_cfg);
    if (node_.buf_size) {
      std::string ident = "gsched-" + node_.node;
      buf_ = util::ShmUtil::Create(ident.c_str(), node_.buf_size);
      GSCHED_CHECK(buf_);
      ShmArea *area = reinterpret_cast<ShmArea *>(buf_.get());
      area->size = 0;
      area->head = 0;
    }
  }
  void Init1() {
    for (const auto &conn : cfg_.conns) {
      if (std::find_if(conn.dsts.begin(), conn.dsts.end(),
                       [this](const auto &item) {
                         return node_.node == item;
                       }) != conn.dsts.end() &&
          !node2buf_.count(conn.src)) {
        auto iter = std::find_if(
            cfg_.nodes.begin(), cfg_.nodes.end(),
            [&conn](const auto &item) { return item.node == conn.src; });
        GSCHED_CHECK(iter != cfg_.nodes.end());
        std::string ident = "gsched-" + iter->node;
        auto buf = util::ShmUtil::Attach(ident.c_str(), iter->buf_size, true);
        GSCHED_CHECK(buf);
        node2buf_.emplace(iter->node, std::move(buf));
      }
    }
  }

  const auto &Params() const { return node_.params; }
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
    // TODO: impl
  }
  void Commit(const std::string &channel, std::size_t size) {
    // TODO: impl
  }
  bool Fetch(const std::string &channel, const void **addr, std::size_t *size) {
    // TODO: impl
    return false;
  }

  void RunOnce() {
    Proc();
    frame_++;
  }
  virtual void Proc() = 0;
};

class ComponentRegistry {
  struct LibraryDeleter {
    void operator()(void *ptr) const {
      if (dlclose(ptr)) {
        throw std::runtime_error(dlerror());
      }
    }
  };

  std::unordered_map<std::string, std::unique_ptr<void, LibraryDeleter>>
      name2library_;
  std::unordered_map<std::string, std::function<std::unique_ptr<Component>()>>
      name2builder_;

public:
  void RegisterLibrary(const std::string &library) {
    if (name2library_.count(library)) {
      throw std::logic_error("library " + library + " exists");
    }
    void *handler = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handler == NULL) {
      throw std::runtime_error(dlerror());
    }
    name2library_.emplace(library,
                          std::unique_ptr<void, LibraryDeleter>(handler));
  }

  void UnRegisterLibrary(const std::string &library) {
    if (!name2library_.count(library)) {
      throw std::logic_error("unknown library " + library);
    }
    name2library_.erase(library);
  }

  bool CheckLibrary(const std::string &library) const {
    return name2library_.count(library);
  }

  template <typename T> void RegisterComponent(std::string name) {
    if (name2builder_.count(name)) {
      throw std::logic_error("component " + name + " exists");
    }
    name2builder_.emplace(std::move(name),
                          []() { return std::make_unique<T>(); });
  }

  void UnRegisterComponent(const std::string &name) {
    if (!name2builder_.count(name)) {
      throw std::logic_error("unknown component " + name);
    }
    name2builder_.erase(name);
  }

  std::unique_ptr<Component> CreateComponent(const std::string &name) {
    return name2builder_.at(name)();
  }

  std::unique_ptr<Component> CreateComponent(const std::string &library,
                                             const std::string &name) {
    if (!CheckLibrary(library)) {
      RegisterLibrary(library);
    }
    return CreateComponent(name);
  }

  GSCHED_DECLARE_SINGLETON(ComponentRegistry)
};

template <typename T> class ComponentRegister {
  std::string name_;

public:
  ~ComponentRegister() {
    ComponentRegistry::Instance()->UnRegisterComponent(name_);
  }
  ComponentRegister(std::string name) : name_(std::move(name)) {
    ComponentRegistry::Instance()->RegisterComponent<T>(name_);
  }
};

} // namespace gsched

#define GSCHED_COMPONENT(name, cls)                                            \
  namespace {                                                                  \
  static ::gsched::ComponentRegister<cls> GSCHED_CAT(g_comp_register__,        \
                                                     __COUNTER__)(name);       \
  }
