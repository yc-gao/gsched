file(GLOB_RECURSE SRCS *.cc)

add_executable(gsched_launcher ${SRCS})
target_link_libraries(gsched_launcher gflags gsched)

install(TARGETS gsched_launcher)

