cmake_minimum_required(VERSION 3.20)
project(iot-telemetry CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(common/ext/libcoap)
add_subdirectory(common)
add_subdirectory(client)
add_subdirectory(server)