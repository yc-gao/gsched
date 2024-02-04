add_executable(schedule_reader test.cpp)
target_link_libraries(schedule_reader PRIVATE nlohmann_json::nlohmann_json)

add_executable(schedule_parser schedule_parser.cpp main.cpp line_filling.cpp)
target_link_libraries(schedule_parser PRIVATE nlohmann_json::nlohmann_json)

add_executable(drawDAG drawDAG.cpp schedule_parser.cpp line_filling.cpp)
target_link_libraries(drawDAG PRIVATE nlohmann_json::nlohmann_json)

install(TARGETS schedule_parser)
