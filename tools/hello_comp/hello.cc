#include <iostream>

#include "gsched/gsched.h"

class HelloComponent : public gsched::Component {
public:
  void RunOnce() override { std::cout << "hello component" << std::endl; }
};

DEFINE_COMPONENT("hello", HelloComponent)
