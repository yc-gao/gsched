#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class AsyncNode : public gsched::AsyncComponent {
  int num_{0};

public:
  using gsched::AsyncComponent::AsyncComponent;

  void RunOnce() override {
    auto role = Param("role");
    if (role == "producer") {
      std::cout << "async producer node, num: " << num_++ << std::endl;
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    } else if (role == "consumer") {
      std::cout << "async consumer node, num: " << num_++ << std::endl;
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    } else {
      std::cout << "async node, num: " << num_++ << std::endl;
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
};

DEFINE_COMPONENT("producer", AsyncNode)
DEFINE_COMPONENT("consumer", AsyncNode)
