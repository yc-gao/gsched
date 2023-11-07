#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class Node0Component : public gsched::IOComponent {
  int num_{0};

public:
  using gsched::IOComponent::IOComponent;

  void RunOnce() override {
    std::cout << Identity() << " RunOnce, num: " << Param<int>("num")
              << ", count: " << num_++ << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
};

DEFINE_COMPONENT("node0", Node0Component)
