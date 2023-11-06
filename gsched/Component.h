#pragma once
#include <dlfcn.h>

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>

namespace gsched {

class Component {
public:
  virtual void RunOnce() = 0;
};

class ComponentFactory {
public:
  virtual std::unique_ptr<Component> Create() const = 0;
};

template <typename T> class ComponentFactoryImpl : public ComponentFactory {
  std::function<std::unique_ptr<Component>()> creator_;

public:
  ComponentFactoryImpl()
      : ComponentFactoryImpl(
            []() -> std::unique_ptr<T> { return std::make_unique<T>(); }) {}

  template <typename F>
  ComponentFactoryImpl(F &&creator)
      : creator_([creator = std::forward<F>(creator)]()
                     -> std::unique_ptr<Component> { return creator(); }) {}

  std::unique_ptr<Component> Create() const override { return creator_(); }
};

class ComponentRegistry {
  std::unordered_map<std::string, void *> libraries_;
  std::unordered_map<std::string, ComponentFactory *> comps_;

public:
  ~ComponentRegistry() {
    for (auto &&item : libraries_) {
      dlclose(item.second);
    }
  }
  bool RegisterComponent(const std::string &name, ComponentFactory *factory) {
    if (comps_.count(name)) {
      return false;
    }
    comps_.emplace(name, factory);
    return true;
  }

  std::unique_ptr<Component> GetComponent(const std::string &name) {
    auto iter = comps_.find(name);
    if (iter != comps_.end()) {
      return iter->second->Create();
    }
    return nullptr;
  }

  bool LoadModule(const std::string &fname) {
    void *handler = dlopen(fname.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handler == NULL) {
      return false;
    }
    libraries_.emplace(fname, handler);
    return true;
  }

  static ComponentRegistry &Instance();
};

// TODO: common construct func
template <typename C> class ComponentRegister {
  ComponentFactoryImpl<C> factory_;

public:
  ComponentRegister(const std::string &name) {
    ComponentRegistry::Instance().RegisterComponent(name, &factory_);
  }
};

} // namespace gsched

#define _CAT(a, b) a##b
#define CAT(a, b) _CAT(a, b)

#define DEFINE_COMPONENT(name, cls)                                            \
  namespace {                                                                  \
  static ::gsched::ComponentRegister<cls> CAT(g_comp_, __COUNTER__)(name);     \
  }
