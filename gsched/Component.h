#pragma once
#include "gsched/AppConfig.h"
#include "gsched/common.h"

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

class ComponentRegister {
  std::string name_;

public:
  ~ComponentRegister();
  ComponentRegister(std::string name,
                    std::function<std::unique_ptr<Component>()> creator);
};

} // namespace gsched

#define GSCHED_COMPONENT(name, cls)                                            \
  namespace {                                                                  \
  static ::gsched::ComponentRegister GSCHED_CAT(g_comp_register__,             \
                                                __COUNTER__)(name, []() {      \
    return std::make_unique<cls>();                                            \
  });                                                                          \
  }
