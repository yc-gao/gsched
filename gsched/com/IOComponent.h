#pragma once

#include "Slice.h"
#include "gsched/Component.h"
#include <memory>

namespace gsched {

class IOComponent : public Component {
  class ComImpl;
  std::unique_ptr<ComImpl> impl_;

public:
  Slice Prepare(std::size_t size);
  void Commit(std::string channel, Slice slice);

  Slice Fetch(std::string channel, bool consume = true);
};

} // namespace gsched
