#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class HelloComponent : public gsched::Component {
  int num_{0};

public:
  void RunOnce() override {
    std::cout << "hello component, num: " << num_++ << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
};

DEFINE_COMPONENT("hello", HelloComponent)
