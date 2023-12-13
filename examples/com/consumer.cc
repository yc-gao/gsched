#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/comm/IOComponent.h"
#include "gsched/component/ComponentRegistry.h"

class ConsumerComponent : public gsched::IOComponent {

public:
  void RunOnce() override {
    auto slice = Fetch("/num");
    if (slice) {
      int num;
      std::memcpy(&num, slice.data(), sizeof(num));
      std::cout << "recv, num: " << num << std::endl;
    }
  }
};

GSCHED_COMPONENT("consumer", ConsumerComponent)
