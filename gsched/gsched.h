#pragma once

#include "AppConfig.h"
#include "Component.h"
#include "IOComponent.h"
#include "SchedulerClient.h"
#include "SchedulerServer.h"
#include "logging.h"

namespace gsched {

inline void Init(int argc, char *argv[]) { google::InitGoogleLogging(argv[0]); }

} // namespace gsched
