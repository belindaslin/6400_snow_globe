cmake_minimum_required(VERSION 3.20)
project(snowglobe C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Third-party libraries, pinned to the versions the 6.4400 assignment framework ships.
# Only glad (a generated GL 3.3 core loader) is kept in the repo, under external/.
include(FetchContent)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING "" FORCE)   # glfw 3.3.2 / glm 0.9.9.8 predate CMake 4
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(gh https://github.com)
FetchContent_Declare(glfw  URL ${gh}/glfw/glfw/archive/refs/tags/3.3.2.tar.gz)
FetchContent_Declare(glm   URL ${gh}/g-truc/glm/archive/refs/tags/0.9.9.8.tar.gz)
FetchContent_Declare(imgui URL ${gh}/ocornut/imgui/archive/refs/tags/v1.78.tar.gz)
FetchContent_Declare(stb   URL ${gh}/nothings/stb/archive/1da9ade1e66195252114f5da497f244704a6c58d.tar.gz)
FetchContent_MakeAvailable(glfw glm imgui stb)

# gloo: scene graph, shaders, mesh/texture loading, ImGui (OpenGL 3.3 core via GLAD).
file(GLOB gloo_srcs gloo/*.cpp gloo/*/*.cpp)
set(glad ${PROJECT_SOURCE_DIR}/external/src/glad)
set(imgui ${imgui_SOURCE_DIR})
add_library(gloo STATIC ${gloo_srcs} ${glad}/src/glad.c
  ${imgui}/imgui.cpp ${imgui}/imgui_demo.cpp ${imgui}/imgui_draw.cpp ${imgui}/imgui_widgets.cpp
  ${imgui}/examples/imgui_impl_glfw.cpp ${imgui}/examples/imgui_impl_opengl3.cpp)
target_include_directories(gloo PUBLIC ${PROJECT_SOURCE_DIR} ${glad}/include
  ${imgui} ${imgui}/examples ${stb_SOURCE_DIR})
target_compile_definitions(gloo PUBLIC IMGUI_IMPL_OPENGL_LOADER_GLAD)
target_link_libraries(gloo PUBLIC glfw glm::glm)

# Fluid solver: pure C++, no GL dependency (headless-testable, easy to time).
add_library(fluid src/fluid/fluid3d.cpp src/snow/particles.cpp)
target_include_directories(fluid PUBLIC src)
target_link_libraries(fluid PUBLIC glm::glm)
target_compile_options(fluid PRIVATE -Wall -Wextra)

add_executable(fluid_test tests/fluid_test.cpp)
target_link_libraries(fluid_test PRIVATE fluid)

# App: macOS caps OpenGL at 4.1 core (no compute shaders), so target that.
add_executable(snowglobe src/main.cpp)
target_link_libraries(snowglobe PRIVATE fluid glfw glm::glm)
if(APPLE)
  target_compile_definitions(snowglobe PRIVATE GL_SILENCE_DEPRECATION)
  target_link_libraries(snowglobe PRIVATE "-framework OpenGL")
endif()
