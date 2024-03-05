#pragma once
#include <system_error>
#include <unordered_map>

#include <dlfcn.h>

#include "gsched/AppConfig.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class Component {
  class ComponentImpl;
  std::unique_ptr<ComponentImpl> impl_;

public:
  ~Component();
  Component();

  void Init(gsched::AppConfig cfg, gsched::NodeConfig node_cfg);
  void Init1();

  const std::unordered_map<std::string, std::string> &Params() const;
  const std::string &Param(const std::string &key) const;
  std::string Param(const std::string &key, std::string def) const;

  void *Prepare(std::size_t size);
  void Commit(const std::string &channel, std::size_t size);
  bool Fetch(const std::string &channel, const void **addr, std::size_t *size);

  void PreProc();
  virtual void Proc() = 0;
  void PostProc();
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
      GSCHED_FATAL << "can't load library " << library << ", library exists";
    }
    void *handler = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handler == NULL) {
      GSCHED_FATAL << "load library " << library << " failed: " << dlerror();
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
