cmake_minimum_required(VERSION 3.16)
project(coap_imu_client LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(Threads REQUIRED)

set(imgui_SOURCE_DIR ../../common/ext/imgui)
set(implot_SOURCE_DIR ../../common/ext/implot)

add_executable(coap_imu_client
  ../src/spline_builder.cpp
  ../src/spline_noise.cpp
  ../src/coap_client.cpp
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
  ${implot_SOURCE_DIR}/implot.cpp
  ${implot_SOURCE_DIR}/implot_items.cpp
  test_main.cpp
)

target_include_directories(coap_imu_client PRIVATE
  ../inc
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
  ${implot_SOURCE_DIR}
)

target_link_directories(${PROJECT_NAME} PUBLIC
  /usr/lib/x86_64-linux-gnu/
  ../common
)

target_link_libraries(coap_imu_client PRIVATE
  glfw
  OpenGL::GL
  Threads::Threads
  coap-3-notls
  iot_common
)  
