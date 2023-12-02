#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class ConsumerComponent : public gsched::IOComponent {

public:
  void RunOnce() override {
    std::this_thread::sleep_for(std::chrono::seconds(1));
    auto packet = Fetch("/num");
    if (packet.size() >= sizeof(int)) {
      std::cout << GetNode()
                << ", num: " << *reinterpret_cast<const int *>(packet.data())
                << std::endl;
      // Consume("/num");
    } else {
      std::cout << GetNode() << ", empty packet" << std::endl;
    }
  }
};

DEFINE_COMPONENT("consumer", ConsumerComponent)
