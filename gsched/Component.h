#pragma once

#include <dlfcn.h>

#include <functional>
#include <memory>
#include <unordered_map>

#include "gsched/logging.h"

namespace gsched {

struct Component {
  virtual void RunOnce() = 0;
};

class ComponentRegistry {
  std::unordered_map<std::string, void *> name2module_;
  std::unordered_map<std::string, std::function<std::unique_ptr<Component>()>>
      name2factory_;

  void LoadLibrary(const std::string &library) {
    GSCHED_CHECK(!name2module_.count(library));
    void *handler = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
    GSCHED_CHECK(handler != NULL);
    name2module_.emplace(library, handler);
  }

public:
  void Register(std::string name,
                std::function<std::unique_ptr<Component>()> factory) {
    GSCHED_CHECK(!name2factory_.count(name));
    name2factory_.emplace(std::move(name), std::move(factory));
  }

  std::unique_ptr<Component> CreateComponent(const std::string &library,
                                             const std::string &name) {
    auto iter = name2factory_.find(name);
    if (iter != name2factory_.end()) {
      return iter->second();
    }
    LoadLibrary(library);
    return name2factory_.at(name)();
  }

  static ComponentRegistry &Instance();
};

template <typename T> class ComponentRegister {
public:
  ComponentRegister(std::string name) {
    ComponentRegistry::Instance().Register(
        std::move(name), []() { return std::make_unique<T>(); });
  }
};

} // namespace gsched

#define GSCHED_COMPONENT(name, cls)                                            \
  namespace {                                                                  \
  static ::gsched::ComponentRegister<cls> g_comp_register(name);               \
  }
