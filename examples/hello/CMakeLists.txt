file(GLOB SRCS *.cc)
add_library(hello SHARED ${SRCS})
target_link_libraries(hello gsched)
install(TARGETS hello)

