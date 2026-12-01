cmake_minimum_required(VERSION 3.25)
project(DrakarEngineLite
        VERSION 0.0.0
        DESCRIPTION "Drakar Engine Lite"
        HOMEPAGE_URL "https://github.com/onyingdev/DrakarLite-GameEngine"
        LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_subdirectory(vendor)

add_library(DrakarEngine STATIC
    src/Render/GL/GLFWWindow.cpp
    src/Render/GL/OpenGLRenderer.cpp
)
target_include_directories(DrakarEngine PUBLIC include)
target_link_libraries(DrakarEngine PUBLIC glad glfw glm)
target_compile_options(DrakarEngine PRIVATE -Wall -Wextra)

# testing executable
# add_executable(Testing testing.cpp)
# target_link_libraries(Testing PRIVATE glfw glad)

add_executable(DrakarLite main.cpp)
target_link_libraries(DrakarLite PRIVATE DrakarEngine)

# cmake -B build                # re-configure (the generator is already cached in build/)
# cmake --build build -j        # build everything
# .\build\Testing.exe           # run