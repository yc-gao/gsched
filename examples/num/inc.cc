#include <cassert>

#include "gsched/Component.h"
#include "gsched/gsched.h"

class PrintComponent : public gsched::Component {
public:
  void Proc() {
    const void *val;
    std::size_t size;
    if (Fetch("/num", &val, &size)) {
      assert(sizeof(int) == size);
      void *buf = Prepare(size);
      *reinterpret_cast<int *>(buf) = *(const int *)val + 1;
      Commit("/inc", size);
    }
  }
};

GSCHED_COMPONENT("inc", PrintComponent);
