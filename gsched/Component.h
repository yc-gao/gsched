#pragma once
#include <dlfcn.h>

#include <string>
#include <unordered_map>

namespace gsched {

class Component {
public:
  virtual void RunOnce() = 0;
};

class ComponentRegistry {
  std::unordered_map<std::string, void *> libraries_;
  std::unordered_map<std::string, Component *> comps_;

public:
  ~ComponentRegistry() {
    for (auto &&item : libraries_) {
      dlclose(item.second);
    }
  }
  bool RegisterComponent(const std::string &name, Component *comp) {
    if (comps_.count(name)) {
      return false;
    }
    comps_.emplace(name, comp);
    return true;
  }

  Component *GetComponent(const std::string &name) {
    auto iter = comps_.find(name);
    if (iter != comps_.end()) {
      return iter->second;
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

template <typename C> class ComponentRegister {
  C comp;

public:
  ComponentRegister(const std::string &name) {
    ComponentRegistry::Instance().RegisterComponent(name, &comp);
  }
};

} // namespace gsched

#define _CAT(a, b) a##b
#define CAT(a, b) _CAT(a, b)

#define DEFINE_COMPONENT(name, cls)                                            \
  namespace {                                                                  \
  static ::gsched::ComponentRegister<cls> CAT(g_comp_, __COUNTER__)(name);     \
  }
