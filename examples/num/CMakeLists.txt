add_library(num SHARED num.cc)
target_link_libraries(num gsched)

add_library(inc SHARED inc.cc)
target_link_libraries(inc gsched)

add_library(print SHARED print.cc)
target_link_libraries(print gsched)

install(TARGETS num inc print
    LIBRARY DESTINATION ${CMAKE_INSTALL_FULL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_FULL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_FULL_BINDIR}
)


