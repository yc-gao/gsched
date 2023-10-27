#pragma once
#include "utils.h"
#include "Scheduler.h"
#include "AppConfig.h"
#include "logging.h"
#include "Component.h"

namespace gsched {

inline bool Init(const char *comm) { return InitLogging(comm); }

} // namespace gsched
