#include "gsched/com/IOComponent.h"
#include "gsched/logging.h"

class ProducerComponent : public gsched::IOComponent {

public:
  void RunOnce() override {
    auto buf = Fetch("/num");
    if (buf) {
      int n = *reinterpret_cast<const int *>(buf.data());
      GSCHED_LOG(INFO) << Param("role") << ", recv num: " << n << std::endl;
    } else {
      GSCHED_LOG(INFO) << Param("role") << ", empty read buffer" << std::endl;
    }
  }
};

GSCHED_COMPONENT("consumer", ProducerComponent)
