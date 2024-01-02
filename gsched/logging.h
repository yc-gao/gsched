#pragma once

#include "utils.h"

#include "glog/logging.h"

namespace gsched {

inline void InitLogging(const char *argv0) { google::InitGoogleLogging(argv0); }

} // namespace gsched

#define GSCHED_DLOG(severity)                                                  \
  DLOG(severity) << "[gsched] [core-" << ::gsched::CoreId() << "] "
#define GSCHED_DINFO GSCHED_DLOG(INFO)
#define GSCHED_DWARNING GSCHED_DLOG(WARNING)
#define GSCHED_DERROR GSCHED_DLOG(ERROR)
#define GSCHED_DFATAL GSCHED_DLOG(FATAL)

#define GSCHED_LOG(severity) LOG(severity)
#define GSCHED_INFO GSCHED_LOG(INFO)
#define GSCHED_WARNING GSCHED_LOG(WARNING)
#define GSCHED_ERROR GSCHED_LOG(ERROR)
#define GSCHED_FATAL GSCHED_LOG(FATAL)

#define GSCHED_CHECK(expr) CHECK(expr)
