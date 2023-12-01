#pragma once

#include <glog/logging.h>

#define GSCHED_LOG(severity) (LOG(severity) << "[gsched] [" << __func__ << "] ")
