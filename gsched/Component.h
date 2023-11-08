#pragma once
#include <dlfcn.h>

#include <functional>
#include <memory>
#include <string>
#include <system_error>
#include <typeindex>
#include <unordered_map>

#include "gsched/AppConfig.h"

namespace gsched {

class Component {
  std::string identity_;
  std::unordered_map<std::string, std::string> params_;

public:
  Component(const std::string &identity, const std::string &params)
      : identity_(identity),
        params_(CfgFromString<std::unordered_map<std::string, std::string>>(
            params)) {}

  const std::string &Identity() const { return identity_; }
  std::string Param(const std::string &key, const std::string &def = "") const {
    auto iter = params_.find(key);
    if (iter == params_.end()) {
      return def;
    }
    return iter->second;
  }

  virtual void AsyncComInit(void *, const std::string &) {}
  virtual void Start(std::function<void(const std::error_code &)> cb) {
    cb(std::error_code());
  }
  virtual void Shutdown() {}

  virtual void RunOnce() = 0;
};

template <typename T> class ComponentFactory;
template <> class ComponentFactory<Component> {
public:
  virtual std::unique_ptr<Component> Create(const std::string &,
                                            const std::string &) const = 0;
};
template <typename T>
class ComponentFactory : public ComponentFactory<Component> {
  std::function<std::unique_ptr<Component>(const std::string &,
                                           const std::string &)>
      creator_;

public:
  ComponentFactory()
      : ComponentFactory([](const std::string &identity,
                            const std::string &params) -> std::unique_ptr<T> {
          return std::make_unique<T>(identity, params);
        }) {}

  template <typename F>
  ComponentFactory(F &&creator)
      : creator_([creator = std::forward<F>(creator)](
                     const std::string &identity,
                     const std::string &params) -> std::unique_ptr<Component> {
          return creator(identity, params);
        }) {}

  std::unique_ptr<Component> Create(const std::string &identity,
                                    const std::string &params) const override {
    return creator_(identity, params);
  }
};

class ComponentRegistry {
  std::unordered_map<std::string, void *> libraries_;
  std::unordered_map<std::string, ComponentFactory<Component> *> comps_;

public:
  ~ComponentRegistry() {
    for (auto &&item : libraries_) {
      dlclose(item.second);
    }
  }
  bool RegisterComponent(const std::string &name,
                         ComponentFactory<Component> *factory) {
    if (comps_.count(name)) {
      return false;
    }
    comps_.emplace(name, factory);
    return true;
  }

  std::unique_ptr<Component> GetComponent(const std::string &identity,
                                          const std::string &params) {
    auto iter = comps_.find(identity);
    if (iter != comps_.end()) {
      return iter->second->Create(identity, params);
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
