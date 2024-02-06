find_package(gflags REQUIRED)

file(GLOB_RECURSE SRCS *.cc)
add_executable(gsched-launcher ${SRCS})
target_link_libraries(gsched-launcher gsched gflags glog::glog)
install(TARGETS gsched-launcher)

