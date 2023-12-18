#pragma once

#include <gflags/gflags.h>
#include <glog/logging.h>

#include "com/IOComponent.h"
#include "component/Component.h"
#include "logging.h"
#include "scheduler/SchedulerClient.h"
#include "scheduler/SchedulerServer.h"

namespace gsched {

void Init(int argc, char *argv[]);

} // namespace gsched
