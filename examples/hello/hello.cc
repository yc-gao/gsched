#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class HelloComponent : public gsched::IOComponent {
  int num_{0};

public:
  void RunOnce() override {
    std::cout << "hello, role: " << Param("role") << std::endl;
    std::cout << "hello, num: " << num_++ << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
};

DEFINE_COMPONENT("hello", HelloComponent)
