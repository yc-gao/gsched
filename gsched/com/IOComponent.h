#pragma once

#include "Slice.h"
#include "gsched/Component.h"

namespace gsched {

class IOComponent : public Component {
public:
  Slice Prepare(std::size_t size) { return {}; }
  void Commit(std::string channel, Slice slice) {}

  Slice Fetch(std::string channel, bool consume = true) { return {}; }
};

} // namespace gsched
