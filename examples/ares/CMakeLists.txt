add_executable(resolver ${CMAKE_CURRENT_SOURCE_DIR}/main.c)

target_link_libraries(resolver
    PRIVATE eventx_ares
)