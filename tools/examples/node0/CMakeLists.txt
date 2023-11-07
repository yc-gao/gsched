file(GLOB_RECURSE SRCS *.cc)

add_library(node0 SHARED ${SRCS})
target_link_libraries(node0 gflags gsched)

install(TARGETS node0)

