#pragma once

#include <glog/logging.h>

#define GSCHED_LOG(severity) (LOG(severity) << "[gsched] [" << __func__ << "] ")
#define GSCHED_CHECK(expr) CHECK(expr) << "[gsched] [" << __func__ << "] "
