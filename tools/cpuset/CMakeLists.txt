file(GLOB_RECURSE SRCS *.cc)

add_executable(cpuset ${SRCS})
target_link_libraries(cpuset gsched gflags pthread)

install(TARGETS cpuset)


