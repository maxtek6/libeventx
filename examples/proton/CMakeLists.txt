add_library(amqp_protocol ${CMAKE_CURRENT_SOURCE_DIR}/amqp.c)
target_include_directories(amqp_protocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(amqp_protocol PUBLIC eventx_proton)

add_executable(send ${CMAKE_CURRENT_SOURCE_DIR}/send.c)
target_link_libraries(send PRIVATE amqp_protocol)

add_executable(recv ${CMAKE_CURRENT_SOURCE_DIR}/recv.c)
target_link_libraries(recv PRIVATE amqp_protocol)