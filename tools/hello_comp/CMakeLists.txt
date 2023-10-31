file(GLOB_RECURSE SRCS *.cc)

add_library(hello_comp SHARED ${SRCS})
target_link_libraries(hello_comp gflags gsched)

install(TARGETS hello_comp)



