file(GLOB_RECURSE SRCS *.cc)

add_executable(gsched_server ${SRCS})
target_link_libraries(gsched_server gsched)

install(TARGETS gsched_server)


