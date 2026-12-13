add_library(httplog_protocol ${CMAKE_CURRENT_SOURCE_DIR}/httplog.c)
target_include_directories(httplog_protocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(httplog_protocol PUBLIC eventx_mysql eventx_yyjson)

add_executable(httplog ${CMAKE_CURRENT_SOURCE_DIR}/client.c)
target_link_libraries(httplog PUBLIC httplog_protocol)

add_executable(httplogd ${CMAKE_CURRENT_SOURCE_DIR}/server.c)
target_link_libraries(httplogd PUBLIC httplog_protocol)