cmake_minimum_required(VERSION 3.20)
project(iot-telemetry-common)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(${PROJECT_NAME} SHARED
  src/spline_sample_codec.cpp
)

target_include_directories(${PROJECT_NAME} PUBLIC
  inc/
  ext/spline/src
)
