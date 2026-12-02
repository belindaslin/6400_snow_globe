cmake_minimum_required(VERSION 3.20)
project(snowglobe CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4)
FetchContent_Declare(glm  GIT_REPOSITORY https://github.com/g-truc/glm.git GIT_TAG 1.0.1)
FetchContent_MakeAvailable(glfw glm)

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
