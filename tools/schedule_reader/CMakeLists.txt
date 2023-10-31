project(schedule_reader)

include_directories(${CMAKE_BINARY_DIR}/_deps/json-src/single_include)

file(GLOB_RECURSE SRCS *.cpp)

add_executable(schedule_reader ${SRCS})
file(COPY "schedule.json" DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
install(TARGETS schedule_reader)


