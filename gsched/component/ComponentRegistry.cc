#include "ComponentRegistry.h"

namespace gsched {

ComponentRegistry *ComponentRegistry::Instance() {
  static ComponentRegistry tmp;
  return &tmp;
}

} // namespace gsched
