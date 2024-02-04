#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class HelloComponent : public gsched::Component {
  int counter_{0};

public:
  void RunOnce() {
    if (Param("name") == "hello") {
      if (!(counter_ % 6)) {
        std::cout << Param("name") << ", sleep 2s" << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(2));
      }
    }
    std::cout << "name: " << Param("name") << ", counter: " << counter_++
              << std::endl;
  }
};

GSCHED_COMPONENT("hello", HelloComponent);
