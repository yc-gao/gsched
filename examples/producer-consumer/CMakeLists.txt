add_library(producer SHARED producer.cc)
target_link_libraries(producer gsched)
install(TARGETS producer)

add_library(consumer SHARED consumer.cc)
target_link_libraries(consumer gsched)
install(TARGETS consumer)

