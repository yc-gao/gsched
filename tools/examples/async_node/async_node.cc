#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/gsched.h"

class AsyncNode : public gsched::AsyncComponent {
  int num_{0};

public:
  using gsched::AsyncComponent::AsyncComponent;

  void do_producer() {
    auto buf = GetBuffer("/num", 4);
    *reinterpret_cast<int *>(buf.data()) = num_;
    Commit("/num");
    std::cout << "producer node, send num: " << num_++ << std::endl;
  }

  void do_consumer() {
    auto buf = GetBuffer("/num");
    if (buf.size() >= sizeof(int)) {
      int num = *reinterpret_cast<int *>(buf.data());
      std::cout << "consumer node, recv packet, size: " << buf.size()
                << ", num: " << num << std::endl;
      Consume("/num");
    } else {
      std::cout << "consumer node, empty" << std::endl;
    }
  }

  void RunOnce() override {
    std::this_thread::sleep_for(std::chrono::seconds(1));
    auto role = Param("role");
    if (role == "producer") {
      do_producer();
    } else if (role == "consumer") {
      do_consumer();
    } else {
      std::cout << "async node, num: " << num_++ << std::endl;
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
};

DEFINE_COMPONENT("producer", AsyncNode)
DEFINE_COMPONENT("consumer", AsyncNode)
