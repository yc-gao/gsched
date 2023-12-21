cmake_minimum_required(VERSION 3.17)
project(gsched VERSION 0.01)

set(CMAKE_CXX_STANDARD 17 CACHE STRING "C++ standard to conform to")
set(CMAKE_CXX_FLAGS "$ENV{CXX_FLAGS} $<$<CONFIG:Debug>:-rdynamic -O0>")

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR}/cmake)

find_package(Boost REQUIRED COMPONENTS filesystem)

file(GLOB_RECURSE SRCS gsched/*.cc)
add_library(gsched SHARED ${SRCS})
target_include_directories(gsched PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gsched PUBLIC dl glog gflags Boost::boost Boost::filesystem)
install(TARGETS gsched)

add_subdirectory(tools)

