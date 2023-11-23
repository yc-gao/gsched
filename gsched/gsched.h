#pragma once

#include "SchedulerClient.h"
#include "SchedulerServer.h"
#include "comp/Component.h"
#include "comp/IOComponent.h"
#include "config/config.h"
#include "logging.h"

namespace gsched {

inline void Init(int argc, char *argv[]) { google::InitGoogleLogging(argv[0]); }

} // namespace gsched
