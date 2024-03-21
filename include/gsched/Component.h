#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <sstream>

namespace gsched {

class Component {
  class ComponentImpl;
  std::unique_ptr<ComponentImpl> impl_;

public:
  ~Component();
  Component();

  ComponentImpl *GetImpl();
  std::int64_t GetFrame() const;

  const std::string &GetParam(const std::string &key) const;
  bool GetParam(const std::string &key, std::string *val) const;
  template <typename T> bool GetParam(const std::string &key, T *ptr) const {
    std::string tmp;
    if (GetParam(key, &tmp)) {
      std::stringstream ss(std::move(tmp));
      ss >> *ptr;
      return true;
    }
    return false;
  }

  void *Prepare(std::size_t size);
  bool Commit(const std::string &channel, std::size_t size);
  bool Fetch(const std::string &channel, const void **addr, std::size_t *size);
  bool FetchLast(const std::string &channel, const void **addr,
                 std::size_t *size);

  virtual void Proc() = 0;
};

class ComponentRegister {
  std::string name_;

public:
  ~ComponentRegister();
  ComponentRegister(std::string name,
                    std::function<std::unique_ptr<Component>()> creator);
};

} // namespace gsched

#define _GSCHED_CAT(x, y) x##y
#define GSCHED_CAT(x, y) _GSCHED_CAT(x, y)

#define GSCHED_COMPONENT(name, cls)                                            \
  namespace {                                                                  \
  static ::gsched::ComponentRegister GSCHED_CAT(g_comp_register__,             \
                                                __COUNTER__)(name, []() {      \
    return std::make_unique<cls>();                                            \
  });                                                                          \
  }
