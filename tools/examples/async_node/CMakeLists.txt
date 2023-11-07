file(GLOB_RECURSE SRCS *.cc)

add_library(async_node SHARED ${SRCS})
target_link_libraries(async_node gflags gsched)

install(TARGETS async_node)

