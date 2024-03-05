find_package(gflags REQUIRED)

file(GLOB_RECURSE SRCS *.cc)
add_executable(gsched-server ${SRCS})
target_link_libraries(gsched-server gsched gflags glog::glog nlohmann_json::nlohmann_json asio::asio)
install(TARGETS gsched-server)


