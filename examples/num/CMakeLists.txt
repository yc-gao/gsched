file(GLOB_RECURSE SRCS *.cc)

add_library(num SHARED ${SRCS})
target_link_libraries(num gsched)

install(TARGETS num)

