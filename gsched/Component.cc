#include "Component.h"

namespace gsched {

ComponentRegistry &ComponentRegistry::Instance() {
  static ComponentRegistry inst;
  return inst;
}

} // namespace gsched
