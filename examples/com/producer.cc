#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class ProducerComponent : public gsched::IOComponent {
  int num_{0};

public:
  void RunOnce() override {
    auto packet = Prepare("/num", 4);
    *reinterpret_cast<int *>(packet.data()) = num_;
    Commit("/num");

    std::cout << GetIdentity() << ", num: " << num_++ << std::endl;
  }
};

DEFINE_COMPONENT("producer", ProducerComponent)
