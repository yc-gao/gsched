#include "gsched/Component.h"

class PrintComponent : public gsched::Component {
  int counter_{0};

public:
  void Proc() {
    void *buf = Prepare(sizeof(counter_));
    *reinterpret_cast<int *>(buf) = counter_++;
    Commit("/num", sizeof(counter_));
  }
};

GSCHED_COMPONENT("num", PrintComponent);
