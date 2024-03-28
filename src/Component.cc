#include "gsched/Component.h"

#include "ComponentImpl.h"
#include "ComponentRegistry.h"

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
void Component::FetchAll(const std::string &channel,
                         std::function<void(const void *, std::size_t)> cb) {
  impl_->FetchAll(channel, std::move(cb));
}

ComponentRegister::~ComponentRegister() {
  ComponentRegistry::Instance()->UnRegisterComponent(node_);
}

ComponentRegister::ComponentRegister(
    std::string node, std::function<std::unique_ptr<Component>()> creator)
    : node_(std::move(node)) {
  ComponentRegistry::Instance()->RegisterComponent(node_, std::move(creator));
}
}  // namespace gsched
