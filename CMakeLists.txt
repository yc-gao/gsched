cmake_minimum_required(VERSION 3.17)
project(gsched VERSION 0.0.1)

add_subdirectory(3rdparty)

add_library(gsched INTERFACE)
target_include_directories(gsched INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gsched INTERFACE glog nlohmann_json::nlohmann_json pthread)

add_subdirectory(tools)

