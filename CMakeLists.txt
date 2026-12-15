cmake_minimum_required(VERSION 3.20)

if(NOT VCPKG_ROOT)
    set(VCPKG_ROOT $ENV{VCPKG_ROOT})
    if(NOT VCPKG_ROOT)
        message(FATAL_ERROR "VCPKG_ROOT environment variable is not set. Please set it to the root of your vcpkg installation.")
    endif()
endif()

set(CMAKE_TOOLCHAIN_FILE "${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "Vcpkg toolchain file")

project(libeventx)

set(CMAKE_C_FLAGS_PROFILE "-O2 -g -fno-omit-frame-pointer" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS_PROFILE "-O2 -g -fno-omit-frame-pointer" CACHE STRING "" FORCE)
set(CMAKE_EXE_LINKER_FLAGS_PROFILE "" CACHE STRING "" FORCE)

find_package(Libevent CONFIG REQUIRED)
find_package(c-ares CONFIG REQUIRED)
find_package(rabbitmq-c CONFIG REQUIRED)
find_package(unofficial-libmariadb CONFIG REQUIRED)
find_package(yyjson CONFIG REQUIRED)

add_library(eventx_common INTERFACE)
target_include_directories(eventx_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(eventx_common INTERFACE libevent::core libevent::extra libevent::pthreads)

add_subdirectory(src)

add_subdirectory(examples)