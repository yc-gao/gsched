include(FetchContent)

find_package(gflags REQUIRED)

find_library(glog_LIBRARY glog REQUIRED)
add_library(glog INTERFACE)
target_link_libraries(glog INTERFACE ${glog_LIBRARY})
