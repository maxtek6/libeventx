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

add_library(httplog_protocol ${CMAKE_CURRENT_SOURCE_DIR}/httplog.c)
target_include_directories(httplog_protocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(httplog_protocol PUBLIC eventx_mysql eventx_yyjson)

add_executable(httplog ${CMAKE_CURRENT_SOURCE_DIR}/client.c)
target_link_libraries(httplog PUBLIC httplog_protocol)

add_executable(httplogd ${CMAKE_CURRENT_SOURCE_DIR}/server.c)
target_link_libraries(httplogd PUBLIC httplog_protocol)