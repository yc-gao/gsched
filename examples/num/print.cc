#include <cassert>
#include <iostream>

#include "gsched/Component.h"

class PrintComponent : public gsched::Component {
 public:
  void Proc() {
    const void *num;
    std::size_t size;
    if (Fetch("/num", &num, &size)) {
      assert(sizeof(int) == size);
    } else {
      std::cout << "fetch num failed" << std::endl;
      return;
    }
    const void *inc;
    if (Fetch("/inc", &inc, &size)) {
      assert(sizeof(int) == size);
    } else {
      std::cout << "fetch inc failed" << std::endl;
      return;
    }

    std::cout << "num: " << *(const int *)num << ", inc: " << *(const int *)inc
              << std::endl;
  }
};

GSCHED_COMPONENT("print", PrintComponent);
