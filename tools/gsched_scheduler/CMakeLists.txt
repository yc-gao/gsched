file(GLOB_RECURSE SRCS *.cc)

add_executable(gsched_scheduler ${SRCS})
target_link_libraries(gsched_scheduler gflags gsched)

install(TARGETS gsched_scheduler)



