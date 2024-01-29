find_package(gflags REQUIRED)

file(GLOB_RECURSE SRCS *.cc)
add_executable(gsched-loader ${SRCS})
target_link_libraries(gsched-loader gsched gflags)
install(TARGETS gsched-loader)

