#include "gsched/Component.h"

#include "gsched/ComponentImpl.h"
#include "gsched/ComponentRegistry.h"

namespace gsched {

Component::~Component() = default;
Component::Component() : impl_(new ComponentImpl()) {}

Component::ComponentImpl *Component::GetImpl() { return impl_.get(); }
std::int64_t Component::GetFrame() const { return impl_->GetFrame(); }

const std::string &Component::GetParam(const std::string &key) const {
  return impl_->GetParam(key);
}
bool Component::GetParam(const std::string &key, std::string *val) const {
  return impl_->GetParam(key, val);
}

void *Component::Prepare(std::size_t size) { return impl_->Prepare(size); }
bool Component::Commit(const std::string &channel, std::size_t size) {
  return impl_->Commit(channel, size);
}
bool Component::Fetch(const std::string &channel, const void **addr,
                      std::size_t *size) {
  return impl_->Fetch(channel, addr, size);
}
bool Component::FetchLast(const std::string &channel, const void **addr,
                          std::size_t *size) {
  return impl_->Fetch(channel, addr, size);
}

ComponentRegister::~ComponentRegister() {
  ComponentRegistry::Instance()->UnRegisterComponent(name_);
}

ComponentRegister::ComponentRegister(
    std::string name, std::function<std::unique_ptr<Component>()> creator)
    : name_(std::move(name)) {
  ComponentRegistry::Instance()->RegisterComponent(name_, std::move(creator));
}
} // namespace gsched
