file(GLOB_RECURSE SRCS *.cc)

add_executable(gsched_loader ${SRCS})
target_link_libraries(gsched_loader gflags gsched)

install(TARGETS gsched_loader)


