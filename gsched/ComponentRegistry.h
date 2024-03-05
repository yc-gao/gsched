#pragma once
#include <functional>
#include <memory>
#include <system_error>
#include <unordered_map>

#include <dlfcn.h>

#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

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

  void RegisterComponent(std::string name,
                         std::function<std::unique_ptr<Component>()> creator) {
    if (name2builder_.count(name)) {
      throw std::logic_error("component " + name + " exists");
    }
    name2builder_.emplace(std::move(name), std::move(creator));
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

} // namespace gsched
