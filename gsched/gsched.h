#pragma once
#include <glog/logging.h>

#include "AppConfig.h"

#include "SchedulerServer.h"
#include "SchedulerClient.h"
#include "Component.h"

namespace gsched {

inline void Init(int argc, char *argv[]) { google::InitGoogleLogging(argv[0]); }

} // namespace gsched
