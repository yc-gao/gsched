#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class Node1Component : public gsched::Component {
  int num_{0};

public:
  using gsched::Component::Component;

  void RunOnce() override {
    std::cout << "node1, num: " << num_++ << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
};

DEFINE_COMPONENT("node1", Node1Component)
