#pragma once
#include <functional>

#include "AppConfig.h"
#include "Component.h"
#include "Scheduler.h"
#include "logging.h"
#include "utils.h"

namespace gsched {

bool Init(const char *comm);

void Signal(int sig, std::function<void(int)> handler);

} // namespace gsched
