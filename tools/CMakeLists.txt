macro(gsched_tool name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} gsched)
    install(TARGETS ${name})
endmacro()

add_subdirectory(gsched_launcher)
add_subdirectory(gsched_server)
add_subdirectory(gsched_loader)
add_subdirectory(schedule_reader)

