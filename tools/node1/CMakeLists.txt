file(GLOB_RECURSE SRCS *.cc)

add_library(node1 SHARED ${SRCS})
target_link_libraries(node1 gflags gsched)

install(TARGETS node1)

