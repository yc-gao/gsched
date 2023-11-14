include(FetchContent)

FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.11.2/json.tar.xz)
FetchContent_MakeAvailable(json)

FetchContent_Declare(GSL
    GIT_REPOSITORY "https://github.com/microsoft/GSL"
    GIT_TAG "v4.0.0"
    GIT_SHALLOW ON
)
FetchContent_MakeAvailable(GSL)

find_package(gflags REQUIRED)

find_library(glog_LIBRARY glog REQUIRED)
add_library(glog INTERFACE)
target_link_libraries(glog INTERFACE ${glog_LIBRARY})


