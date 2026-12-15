add_library(eventx_internal_headers INTERFACE)
target_include_directories(eventx_internal_headers INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

add_library(eventx_mysql 
    STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/mysql.c
    ${CMAKE_CURRENT_SOURCE_DIR}/mysql_pool.c
    ${CMAKE_CURRENT_SOURCE_DIR}/mysql_win32.c
    ${CMAKE_CURRENT_SOURCE_DIR}/mysql_posix.c
)

target_link_libraries(
    eventx_mysql 
    PUBLIC eventx_common unofficial::libmariadb
    PRIVATE eventx_internal_headers)

add_library(eventx_yyjson
    STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/yyjson.c
)

target_link_libraries(
    eventx_yyjson
    PUBLIC eventx_common yyjson::yyjson
    PRIVATE eventx_internal_headers
)


add_library(eventx_ares
    STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/evares.c
)

target_link_libraries(
    eventx_ares
    PUBLIC eventx_common c-ares::cares
    PRIVATE eventx_internal_headers
)
