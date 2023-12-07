#pragma once

namespace gsched {

class Component {
public:
  virtual void RunOnce() = 0;
};

} // namespace gsched
