cmake_minimum_required(VERSION 3.16)
project(gsched VERSION 0.0.1)

set(CMAKE_CXX_STANDARD 17 CACHE STRING "C++ standard to conform to")

add_subdirectory(3rdparty)

file(GLOB_RECURSE SRCS gsched/*.cc)
add_library(gsched SHARED ${SRCS})
target_include_directories(gsched PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gsched PUBLIC pthread dl asio glog gflags nlohmann_json::nlohmann_json)
install(TARGETS gsched)

add_subdirectory(tools)
add_subdirectory(examples)

