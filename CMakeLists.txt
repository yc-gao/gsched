cmake_minimum_required(VERSION 3.17)
project(gsched VERSION 0.0.1)

add_subdirectory(3rdparty)

file(GLOB_RECURSE SRCS gsched/*.cc)
add_library(gsched SHARED ${SRCS})
target_include_directories(gsched PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gsched PUBLIC pthread asio glog nlohmann_json::nlohmann_json dl Microsoft.GSL::GSL)
install(TARGETS gsched)

add_subdirectory(tools)
add_subdirectory(examples)

