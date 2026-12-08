cmake_minimum_required(VERSION 3.16)
project(BackroomsGL LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 99)

# ---- third party: GLFW is built from the bundled source --------------------
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)

# ---- GLAD loader ----------------------------------------------------------
add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)

# ---- the game -------------------------------------------------------------
add_executable(BackroomsGL
    src/main.cpp
    src/Level.cpp
    src/Hud.cpp
    src/PngWriter.cpp
)

target_include_directories(BackroomsGL PRIVATE
    src
    third_party/glm
)

target_link_libraries(BackroomsGL PRIVATE glfw glad)

if (WIN32)
    target_link_libraries(BackroomsGL PRIVATE opengl32 gdi32)
else()
    target_link_libraries(BackroomsGL PRIVATE GL)
endif()

# keep the shader files next to the executable, they are read from disk at runtime
add_custom_command(TARGET BackroomsGL POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/shaders
            $<TARGET_FILE_DIR:BackroomsGL>/shaders
    COMMENT "copying shaders next to the executable")
