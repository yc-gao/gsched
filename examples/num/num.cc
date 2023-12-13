#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/comm/IOComponent.h"
#include "gsched/component/Component.h"
#include "gsched/component/ComponentRegistry.h"

class NumComponent : public gsched::IOComponent {
  int num_{0};

public:
  void RunOnce() override {
    std::cout << "hello, num: " << num_++ << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
};

GSCHED_COMPONENT("num", NumComponent)
