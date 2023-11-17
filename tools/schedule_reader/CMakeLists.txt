project(schedule_reader)

include_directories(${CMAKE_BINARY_DIR}/_deps/json-src/single_include)

# file(GLOB_RECURSE SRCS *.cpp)

add_executable(schedule_reader test.cpp)
file(COPY "schedule.json" DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
file(COPY "schedule2.json" DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
install(TARGETS schedule_reader)

add_executable(schedule_parser schedule_parser.cpp main.cpp serial_sched.cpp line_filling.cpp)
add_executable(drawDAG drawDAG.cpp schedule_parser.cpp serial_sched.cpp line_filling.cpp)

