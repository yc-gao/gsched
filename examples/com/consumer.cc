#include <chrono>
#include <iostream>
#include <thread>

#include "gsched/comm/IOComponent.h"
#include "gsched/component/ComponentRegistry.h"

class ConsumerComponent : public gsched::IOComponent {

public:
  void RunOnce() override {}
};

GSCHED_COMPONENT("consumer", ConsumerComponent)
