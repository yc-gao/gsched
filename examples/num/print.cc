#include "gsched/gsched.h"

class PrintComponent : public gsched::Component {
public:
  void Proc() {
    const void *num;
    std::size_t size;
    if (Fetch("/num", &num, &size)) {
      GSCHED_CHECK(sizeof(int) == size);
    } else {
      GSCHED_INFO << "fetch num failed";
      return;
    }
    const void *inc;
    if (Fetch("/inc", &inc, &size)) {
      GSCHED_CHECK(sizeof(int) == size);
    } else {
      GSCHED_INFO << "fetch inc failed";
      return;
    }

    GSCHED_INFO << "num: " << *(const int *)num
                << ", inc: " << *(const int *)inc;
  }
};

GSCHED_COMPONENT("print", PrintComponent);
