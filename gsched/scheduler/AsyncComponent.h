#pragma once
#include <chrono>
#include <functional>
#include <memory>
#include <system_error>

#include <asio.hpp>
#include <gsl/span>

#include "EventLoop.h"
#include "common.h"
#include "gsched/AppConfig.h"
#include "gsched/Component.h"
#include "gsched/common.h"
#include "gsched/logging.h"

namespace gsched {

class AsyncComponent : public Component {

public:
  using Component::Component;

  void AsyncComInit(void *ctx, const std::string &connections) override {}
  void Start() override {}
  void Shutdown() override {}
};

} // namespace gsched
