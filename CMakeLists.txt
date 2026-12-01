cmake_minimum_required(VERSION 4.1)

project(GreenTriangle LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# SFML is used only for the window, OpenGL context, and event handling.
find_package(SFML 3 COMPONENTS Window REQUIRED)
find_package(glew REQUIRED)
find_package(OpenGL REQUIRED)

add_executable(GreenTriangle main.cpp)

target_link_libraries(GreenTriangle PRIVATE
        SFML::Window
        GLEW::GLEW
        OpenGL::GL
)

# Put shader files in the build tree and pass their absolute path to the app.
set(SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${SHADER_OUTPUT_DIR}")
configure_file(shaders/triangle.vert "${SHADER_OUTPUT_DIR}/triangle.vert" COPYONLY)
configure_file(shaders/triangle.frag "${SHADER_OUTPUT_DIR}/triangle.frag" COPYONLY)
target_compile_definitions(GreenTriangle PRIVATE
        GREEN_TRIANGLE_SHADER_DIR="${SHADER_OUTPUT_DIR}"
)

target_compile_options(GreenTriangle PRIVATE -Wall -Wextra -Wpedantic)
