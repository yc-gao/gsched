#include <cassert>
#include <iostream>

#include "gsched/Component.h"

class HelloComponent : public gsched::Component {
  int counter_{0};

  void DoProducer() {
    void *buf = Prepare(sizeof(counter_));
    if (!buf) {
      std::cout << "producer send failed\n";
      return;
    }
    *reinterpret_cast<int *>(buf) = counter_;
    Commit("/num", sizeof(counter_));
    std::cout << "producer, frame: " << GetFrame() << ", num: " << counter_++
              << std::endl;
  }
  void DoConsumer() {
    std::cout << "consumer fetch all" << std::endl;
    FetchAll("/num", [this](const void *val, std::size_t size) {
      assert(sizeof(int) == size);
      std::cout << "consumer, frame: " << GetFrame()
                << ", num: " << *(const int *)(val) << std::endl;
    });
    // const void *val;
    // std::size_t size;
    // if (Fetch("/num", &val, &size)) {
    //   assert(sizeof(int) == size);
    //   std::cout << "consumer, frame: " << GetFrame()
    //             << ", num: " << *(const int *)(val) << std::endl;
    // } else {
    //   std::cout << "consumer, fetch none" << std::endl;
    // }
  }

 public:
  void Proc() {
    if (GetParam("role") == "producer") {
      DoProducer();
    } else {
      DoConsumer();
    }
  }
};

GSCHED_COMPONENT("hello", HelloComponent);
