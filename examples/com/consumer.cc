#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/com/IOComponent.h"
#include "gsched/component/ComponentRegistry.h"
#include "gsched/logging.h"

class ConsumerComponent : public gsched::IOComponent {

public:
  void RunOnce() override {
    auto slice = Fetch("/num");
    if (slice) {
      int num;
      std::memcpy(&num, slice.data(), sizeof(num));
      GSCHED_LOG(INFO) << "recv, num: " << num << std::endl;
    }
  }
};

GSCHED_COMPONENT("consumer", ConsumerComponent)
