#pragma once
#include <functional>
#include <memory>
#include <system_error>
#include <unordered_map>

#include <dlfcn.h>

#include "gsched/config/config.h"

namespace gsched {

class SchedulerClient;

class Component {
  std::string node_;
  NodeConfig::Entry cfg_;

public:
  virtual ~Component() {}
  virtual void Init(SchedulerClient *sche);
  virtual void Start(std::function<void(std::error_code)> cb) {}
  virtual void Shutdown(std::function<void(std::error_code)> cb) {}

  virtual void RunOnce() = 0;

  void Start() {
    Start([](std::error_code) {});
  }
  void Shutdown() {
    Shutdown([](std::error_code) {});
  }
  std::string GetNode() { return node_; }
  std::string Param(const std::string &key) { return cfg_.parameters[key]; }
};

template <typename C> class ComponentFactory;
template <> class ComponentFactory<Component> {
public:
  virtual std::unique_ptr<Component> Create() = 0;
};

template <typename C>
class ComponentFactory : public ComponentFactory<Component> {
public:
  std::unique_ptr<Component> Create() { return std::make_unique<C>(); }
};

class ComponentRegistry {
  std::unordered_map<std::string, void *> libraries_;
  std::unordered_map<std::string, ComponentFactory<Component> *> comps_;

public:
  virtual ~ComponentRegistry() {
    for (auto &&item : libraries_) {
      dlclose(item.second);
    }
  }

  bool LoadModule(const std::string &fname) {
    if (libraries_.count(fname)) {
      return true;
    }
    void *handler = dlopen(fname.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handler == NULL) {
      return false;
    }
    libraries_.emplace(fname, handler);
    return true;
  }

  bool RegisterComponent(const std::string &name,
                         ComponentFactory<Component> *factory) {
    if (comps_.count(name)) {
      return false;
    }
    comps_.emplace(name, factory);
    return true;
  }

  std::unique_ptr<Component> GetComponent(const std::string &identity) {
    auto iter = comps_.find(identity);
    if (iter != comps_.end()) {
      return iter->second->Create();
    }
    return nullptr;
  }

  std::unique_ptr<Component> LoadComponent(const std::string &fname,
                                           const std ::string &identity) {
    if (!LoadModule(fname)) {
      return nullptr;
    }
    return GetComponent(identity);
  }

  static ComponentRegistry &Instance();
};

template <typename C> class ComponentRegister {
  ComponentFactory<C> factory_;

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
