#pragma once

#include "glog/logging.h"

namespace gsched {

inline void InitLogging(const char *argv0) { google::InitGoogleLogging(argv0); }

} // namespace gsched

#define GSCHED_DLOG(severity)                                                  \
  DLOG(severity) << "[gsched-debug] [" << __func__ << "] "

#define GSCHED_LOG(severity) (LOG(severity) << "[gsched] [" << __func__ << "] ")
#define GSCHED_CHECK(expr) CHECK(expr) << "[gsched] [" << __func__ << "] "
