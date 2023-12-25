#include "gsched/com/IOComponent.h"
#include "gsched/logging.h"

class ProducerComponent : public gsched::IOComponent {
  int num_{0};

public:
  void RunOnce() override {
    auto buf = Prepare("/num", sizeof(num_));
    std::memcpy(buf.data(), &num_, sizeof(num_));
    Commit("/num", std::move(buf));

    GSCHED_LOG(INFO) << Param("role", "producer") << ", num: " << num_++
                     << std::endl;
  }
};

GSCHED_COMPONENT("producer", ProducerComponent)
