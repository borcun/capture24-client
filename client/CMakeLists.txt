cmake_minimum_required(VERSION 3.20)
project(iot-telemetry-client)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(Threads REQUIRED)

set(imgui_SOURCE_DIR ../common/ext/imgui)
set(implot_SOURCE_DIR ../common/ext/implot)

option(ENABLE_CUSTOM_SPLINE "Enable custom spline" OFF)

add_executable(${PROJECT_NAME}
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
  ${implot_SOURCE_DIR}/implot.cpp
  ${implot_SOURCE_DIR}/implot_items.cpp
  src/capture24_reader.cpp
  src/coap_client.cpp
  src/client_visualizer.cpp
  src/main.cpp
)

if(ENABLE_CUSTOM_SPLINE)
  add_subdirectory(test)
endif()

target_include_directories(${PROJECT_NAME} PUBLIC
  inc/
  ../common/inc
  ../common/ext/spline/src
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
  ${implot_SOURCE_DIR}
)

target_link_directories(${PROJECT_NAME} PUBLIC
  /usr/lib/x86_64-linux-gnu/
  ../common
)

target_link_libraries(${PROJECT_NAME} PRIVATE
  glfw
  OpenGL::GL
  Threads::Threads
  coap-3-notls
  iot-telemetry-common
)  
