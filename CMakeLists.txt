cmake_minimum_required(VERSION 3.17)
project(gsched VERSION 0.01)

set(CMAKE_CXX_STANDARD 17 CACHE STRING "C++ standard to conform to")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -rdynamic -O0" CACHE STRING "C++ flags when debug")

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR}/cmake)

include(FetchContent)
FetchContent_Declare(asio_repo
    GIT_REPOSITORY "https://github.com/chriskohlhoff/asio.git"
    GIT_TAG "asio-1-28-2"
    GIT_SHALLOW ON
)
FetchContent_Populate(asio_repo)
add_library(asio INTERFACE)
target_include_directories(asio INTERFACE ${asio_repo_SOURCE_DIR}/asio/include)

FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
FetchContent_MakeAvailable(json)
find_package(Boost REQUIRED COMPONENTS filesystem)

file(GLOB_RECURSE SRCS gsched/*.cc)
add_library(gsched SHARED ${SRCS})
target_include_directories(gsched PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(gsched PUBLIC dl pthread glog gflags nlohmann_json::nlohmann_json asio Boost::boost Boost::filesystem)
install(TARGETS gsched)

add_subdirectory(tests)
add_subdirectory(tools)
add_subdirectory(examples)

