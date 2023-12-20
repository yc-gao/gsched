#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/com/IOComponent.h"
#include "gsched/component/ComponentRegistry.h"
#include "gsched/logging.h"

class ProducerComponent : public gsched::IOComponent {
  int num_{0};

public:
  void RunOnce() override {
    GSCHED_LOG(INFO) << "send, num: " << num_ << std::endl;
    auto slice = Prepare("/num", sizeof(num_));
    std::memcpy(slice.data(), &num_, sizeof(num_));
    Commit("/num", std::move(slice));
    num_++;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
};

GSCHED_COMPONENT("producer", ProducerComponent)
