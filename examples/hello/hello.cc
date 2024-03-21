#include <cassert>
#include <iostream>
#include <thread>

#include "gsched/Component.h"
#include "gsched/gsched.h"

class HelloComponent : public gsched::Component {
  int counter_{0};

public:
  void Proc() {
    if (GetParam("name") == "hello") {
      void *buf = Prepare(sizeof(counter_));
      if (!buf) {
        std::cout << GetParam("name") << " send failed\n";
        return;
      }
      *reinterpret_cast<int *>(buf) = counter_;
      Commit("/num", sizeof(counter_));
      std::cout << GetParam("name") << ", frame: " << GetFrame()
                << ", num: " << counter_++ << std::endl;
    } else {
      const void *val;
      std::size_t size;
      if (Fetch("/num", &val, &size)) {
        assert(sizeof(int) == size);
        std::cout << GetParam("name") << ", frame: " << GetFrame()
                  << ", num: " << *(const int *)(val) << std::endl;
      }
    }
  }
};

GSCHED_COMPONENT("hello", HelloComponent);
