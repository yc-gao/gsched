find_library(glog_LIBRARIES NAMES glog REQUIRED)
find_path(glog_INCLUDE_DIRS glog/logging.h REQUIRED)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(glog DEFAULT_MSG glog_LIBRARIES glog_INCLUDE_DIRS)

add_library(glog::glog INTERFACE IMPORTED)
target_include_directories(glog::glog INTERFACE "${glog_INCLUDE_DIRS}")
target_link_libraries(glog::glog INTERFACE ${glog_LIBRARIES})

