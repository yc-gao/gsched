find_package(gflags REQUIRED)

file(GLOB_RECURSE SRCS *.cc)
add_executable(gsched-server ${SRCS})
target_link_libraries(gsched-server gsched gflags)
install(TARGETS gsched-server)


