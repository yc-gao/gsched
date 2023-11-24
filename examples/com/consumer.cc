#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class ConsumerComponent : public gsched::IOComponent {

public:
  void RunOnce() override {
    auto packet = Fetch("/num");
    if (packet.size() >= sizeof(int)) {
      std::cout << GetIdentity()
                << ", num: " << *reinterpret_cast<const int *>(packet.data())
                << std::endl;
      Consume("/num");
    } else {
      std::cout << GetIdentity() << ", empty packet" << std::endl;
    }
  }
};

DEFINE_COMPONENT("consumer", ConsumerComponent)
