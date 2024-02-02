add_library(hello SHARED hello.cc)
target_link_libraries(hello gsched)
install(TARGETS hello)

add_library(hello1 SHARED hello1.cc)
target_link_libraries(hello1 gsched)
install(TARGETS hello1)

