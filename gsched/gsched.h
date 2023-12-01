#pragma once

#include "comp/Component.h"
#include "comp/IOComponent.h"
#include "config/config.h"
#include "scheduler/scheduler.h"
#include "support/logging.h"

namespace gsched {

inline void Init(int argc, char *argv[]) { google::InitGoogleLogging(argv[0]); }

} // namespace gsched
