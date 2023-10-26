#pragma once
#include "AppConfig.h"
#include "logging.h"

namespace gsched {

inline bool Init(const char *comm) { return InitLogging(comm); }

} // namespace gsched
