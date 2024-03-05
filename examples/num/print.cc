#include <cassert>
#include <iostream>

#include "gsched/Component.h"
#include "gsched/gsched.h"

class PrintComponent : public gsched::Component {
public:
  void Proc() {
    const void *num;
    std::size_t size;
    if (Fetch("/num", &num, &size)) {
      assert(sizeof(int) == size);
    } else {
      std::cout << "fetch num failed";
      return;
    }
    const void *inc;
    if (Fetch("/inc", &inc, &size)) {
      assert(sizeof(int) == size);
    } else {
      std::cout << "fetch inc failed";
      return;
    }

    std::cout << "num: " << *(const int *)num << ", inc: " << *(const int *)inc;
  }
};

GSCHED_COMPONENT("print", PrintComponent);
