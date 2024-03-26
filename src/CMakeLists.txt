find_package(gflags REQUIRED)
find_package(asio REQUIRED)
find_package(json REQUIRED)
find_package(glog REQUIRED)

set(SRCS Component.cc  ComponentImpl.cc  ComponentRegistry.cc  gsched.cc)
add_library(gsched SHARED ${SRCS})
target_include_directories(gsched PUBLIC
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_FULL_INCLUDEDIR}>"
)
target_link_libraries(gsched PUBLIC
    "$<BUILD_INTERFACE:dl;rt;nlohmann_json::nlohmann_json;asio::asio;glog::glog>"
    "$<INSTALL_INTERFACE:dl>"
)
install(TARGETS gsched
    EXPORT gschedTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_FULL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_FULL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_FULL_BINDIR}
)
install(EXPORT gschedTargets
    FILE gschedConfig.cmake
    DESTINATION ${CMAKE_INSTALL_FULL_LIBDIR}/cmake/gsched
)

add_executable(gsched-launcher gsched_launcher.cc)
target_link_libraries(gsched-launcher gsched gflags)

add_executable(gsched-server gsched_server.cc)
target_link_libraries(gsched-server gsched gflags)

add_executable(gsched-loader gsched_loader.cc)
target_link_libraries(gsched-loader gsched gflags)

install(TARGETS gsched-launcher gsched-server gsched-loader
    LIBRARY DESTINATION ${CMAKE_INSTALL_FULL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_FULL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_FULL_BINDIR}
)
