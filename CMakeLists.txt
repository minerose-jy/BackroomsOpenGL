cmake_minimum_required(VERSION 3.16)
project(BackroomsOpenGL LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Build GLFW from provided source package (no docs/tests/examples)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw-3.4)

# GLAD static library from provided glad.zip
add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)

add_executable(BackroomsOpenGL
    src/main.cpp
    src/ProceduralTextures.cpp
    src/LevelGenerator.cpp
    src/MeshBuilder.cpp
    src/MinimapHUD.cpp
)

target_include_directories(BackroomsOpenGL PRIVATE
    include
    third_party/glad/include
    third_party/glm
)

target_link_libraries(BackroomsOpenGL PRIVATE
    glfw
    glad
)

if(WIN32)
    target_link_libraries(BackroomsOpenGL PRIVATE opengl32)
    if(MSVC)
        target_compile_options(BackroomsOpenGL PRIVATE /utf-8 /W3)
        target_compile_definitions(BackroomsOpenGL PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    else()
        target_compile_options(BackroomsOpenGL PRIVATE -Wall -Wextra -O2)
    endif()
endif()

# Copy independent shader files next to the built executable
add_custom_command(TARGET BackroomsOpenGL POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/shaders"
        "$<TARGET_FILE_DIR:BackroomsOpenGL>/shaders"
)
