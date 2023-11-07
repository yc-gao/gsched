#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class AsyncNode : public gsched::AsyncComponent {
  int num_{0};

public:
  using gsched::AsyncComponent::AsyncComponent;

  void RunOnce() override {
    std::cout << "async node, num: " << num_++ << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
};

DEFINE_COMPONENT("async_node", AsyncNode)
