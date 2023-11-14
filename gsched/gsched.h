#pragma once
#include <glog/logging.h>

#include "AppConfig.h"
#include "Component.h"
#include "IOComponent.h"
#include "SchedulerClient.h"
#include "SchedulerServer.h"

namespace gsched {

inline void Init(int argc, char *argv[]) { google::InitGoogleLogging(argv[0]); }

} // namespace gsched
