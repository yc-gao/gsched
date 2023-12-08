#pragma once
#include <dlfcn.h>

#include <memory>
#include <unordered_map>

#include "Component.h"
#include "gsched/logging.h"

namespace gsched {

class ComponentFactory {
public:
  virtual std::unique_ptr<Component> Build() = 0;
};

class ComponentRegistry {
  std::unordered_map<std::string, void *> name2module_;
  std::unordered_map<std::string, std::unique_ptr<ComponentFactory>>
      name2factory_;

public:
  void Register(std::string name, std::unique_ptr<ComponentFactory> factory) {
    GSCHED_CHECK(!name2factory_.count(name));
    name2factory_.emplace(std::move(name), std::move(factory));
  }

  void *LoadModule(std::string library) {
    if (name2module_.count(library)) {
      return name2module_[library];
    }
    void *handler = dlopen(library.c_str(), RTLD_NOW | RTLD_LOCAL);
    GSCHED_CHECK(handler);
    return handler;
  }

  std::unique_ptr<Component> CreateComponent(std::string name) {
    return name2factory_.at(name)->Build();
  }

  std::unique_ptr<Component> CreateComponent(std::string library,
                                             std::string name) {
    name2module_.emplace(library, LoadModule(library));
    return CreateComponent(std::move(name));
  }

  static ComponentRegistry *Instance();
};

template <typename T> class ComponentRegister {
  class ComponentFactoryImpl : public ComponentFactory {
  public:
    std::unique_ptr<Component> Build() override {
      return std::make_unique<T>();
    }
  };

public:
  ComponentRegister(std::string name) {
    ComponentRegistry::Instance()->Register(
        std::move(name), std::make_unique<ComponentFactoryImpl>());
  }
};

} // namespace gsched

#define GSCHED_COMPONENT(name, cls)                                            \
  namespace {                                                                  \
  static ::gsched::ComponentRegister<cls> g_comp_register(name);               \
  }
