include(FetchContent)


FetchContent_Declare(asio_repo
    GIT_REPOSITORY "https://github.com/chriskohlhoff/asio.git"
    GIT_TAG "asio-1-28-2"
    GIT_SHALLOW ON
)
FetchContent_Populate(asio_repo)
add_library(asio INTERFACE)
target_include_directories(asio INTERFACE ${asio_repo_SOURCE_DIR}/asio/include)

FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.11.2/json.tar.xz)
FetchContent_MakeAvailable(json)

set(BUILD_SHARED_LIBS OFF)
FetchContent_Declare(glog
    GIT_REPOSITORY "https://github.com/google/glog.git"
    GIT_TAG "v0.6.0"
    GIT_SHALLOW ON
)
FetchContent_MakeAvailable(glog)

# find_package(gflags REQUIRED)
#
# find_library(glog_LIBRARY glog REQUIRED)
# add_library(glog INTERFACE)
# target_link_libraries(glog INTERFACE ${glog_LIBRARY})
#
#
