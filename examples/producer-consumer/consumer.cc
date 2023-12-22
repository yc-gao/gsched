#include "gsched/com/IOComponent.h"
#include "gsched/logging.h"

class ProducerComponent : public gsched::IOComponent {
  int num_{0};

public:
  void RunOnce() override {
    GSCHED_LOG(INFO) << "consumer, num: " << num_++ << std::endl;
  }
};

GSCHED_COMPONENT("consumer", ProducerComponent)
