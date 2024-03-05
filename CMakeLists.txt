cmake_minimum_required(VERSION 3.17)
project(gsched VERSION 2.0.0)

include(GNUInstallDirs)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

set(CMAKE_CXX_STANDARD 17 CACHE STRING "C++ standard to conform to")
set(CMAKE_CXX_STANDARD_REQUIRED ON CACHE BOOL "Require the specified C++ standard for all targets")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -pipe")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -O0 -rdynamic -fno-omit-frame-pointer -fno-optimize-sibling-calls -fno-inline")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")

find_package(asio REQUIRED)
find_package(json REQUIRED)
find_package(glog REQUIRED)

file(GLOB_RECURSE SRCS gsched/*.cc)
add_library(gsched SHARED ${SRCS})
target_include_directories(gsched PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include;${CMAKE_CURRENT_SOURCE_DIR}>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)
target_link_libraries(gsched PUBLIC dl)
target_link_libraries(gsched PRIVATE rt nlohmann_json::nlohmann_json asio::asio glog::glog)

add_subdirectory(tools)
add_subdirectory(examples)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/gsched DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(TARGETS gsched gsched-launcher gsched-loader gsched-server
    EXPORT gschedTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(EXPORT gschedTargets
        FILE gschedTargets.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/gsched
)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/assets/setup.bash DESTINATION ${CMAKE_INSTALL_PREFIX})
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/cmake/gschedConfig.cmake DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/gsched)

set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME "deeproute-${CMAKE_PROJECT_NAME}")
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "gsched gsched@deeproute.ai")
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libc6")
set(CPACK_DEBIAN_PACKAGE_ARCHITECTURE ${CMAKE_SYSTEM_PROCESSOR})
include(CPack)

