#pragma once
#include <dlfcn.h>

#include <string>
#include <unordered_map>

namespace gsched {

class Component {
public:
  virtual void RunOnce() = 0;
};

class ComponentFactory {
  std::unordered_map<std::string, void *> libraries_;
  std::unordered_map<std::string, Component *> comps_;

public:
  ~ComponentFactory() {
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
    if (comps_.count(name)) {
      return nullptr;
    }
    return comps_[name];
  }

  bool LoadModule(const std::string &fname) {
    void *handler = dlopen(fname.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handler == NULL) {
      return false;
    }
    libraries_.emplace(fname, handler);
    return true;
  }

  static ComponentFactory &Instance();
};

} // namespace gsched

#define _CAT(a, b) a##b
#define CAT(a, b) _CAT(a, b)

#define DEFINE_COMPONENT(name, cls)                                            \
  namespace {                                                                  \
  class CAT(ComponentRegistry, __COUNTER__) {                                  \
  public:                                                                      \
    CAT(ComponentRegistry, __COUNTER__)() {                                    \
      static cls comp;                                                         \
      ::gsched::ComponentFactory::Instance().RegisterComponent(name, &comp);   \
    }                                                                          \
  };                                                                           \
  static CAT(ComponentRegistry, __COUNTER__) CAT(g_comp, __COUNTER__);         \
  }
