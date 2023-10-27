#include "Component.h"

namespace gsched {

ComponentFactory &ComponentFactory::Instance() {
  static ComponentFactory inst;
  return inst;
}

} // namespace gsched
