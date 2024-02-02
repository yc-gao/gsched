#include <iostream>

#include "gsched/gsched.h"

class HelloComponent : public gsched::Component {
  int counter_{0};

public:
  void RunOnce() {
    std::cout << "name: " << Params().at("name") << ", counter: " << counter_++
              << std::endl;
  }
};

GSCHED_COMPONENT("hello", HelloComponent);
