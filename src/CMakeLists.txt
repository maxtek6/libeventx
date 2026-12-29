# Copyright (c) 2026 Maxtek Consulting
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
# 
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

add_library(eventx_internal_headers INTERFACE)
target_include_directories(eventx_internal_headers INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

add_library(eventx_curl STATIC ${CMAKE_CURRENT_SOURCE_DIR}/curl.c)
target_link_libraries(
    eventx_curl
    PUBLIC eventx_common CURL::libcurl
    PRIVATE eventx_internal_headers
)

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

file(GLOB_RECURSE GRPC_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/grpc*.cpp")

add_library(eventx_grpc
    STATIC
    ${GRPC_SOURCES}
)

target_include_directories(eventx_grpc
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/grpc)

target_link_libraries(
    eventx_grpc
    PUBLIC eventx_common gRPC::grpc++ protobuf::libprotobuf
    PRIVATE eventx_internal_headers eventx_ares
)

add_library(eventx_proton
    STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/qpid_proton.c
)

target_link_libraries(
    eventx_proton
    PUBLIC eventx_common Proton::core Proton::qpid-proton
    PRIVATE eventx_internal_headers
)