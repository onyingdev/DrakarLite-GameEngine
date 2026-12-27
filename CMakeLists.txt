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

# programs and shared libraries all go in build/, so a program finds its libraries next to it
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})   # programs, and .dll on Windows
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})   # .so on Linux
set(CMAKE_BUILD_RPATH_USE_ORIGIN ON)                      # Linux only looks next to the program if told to

add_subdirectory(vendor)

# shared (.dll / .so), so the programs and later the compiled scripts all use the same engine
add_library(DrakarEngine SHARED
    src/Components/CameraComponent.cpp
    src/Core/FileManager.cpp
    src/Core/InputManager.cpp
    src/Core/engine.cpp
    src/Core/Scene/Object.cpp
    src/Core/Scene/Scene.cpp
    src/Core/Services/GLFWKeyboard.cpp
    src/Core/Services/GLFWMouse.cpp
    src/Editor/Editor.cpp
    src/Editor/Panels/InspectorPanel.cpp
    src/Editor/Panels/SceneTreePanel.cpp
    src/Editor/Panels/StatsPanel.cpp
    src/Render/GL/GLFWWindow.cpp
    src/Render/GL/OpenGLRenderer.cpp
    src/Render/GL/GLModel.cpp
    src/Render/GL/GLShader.cpp
    src/Render/Assets/GLTFLoader.cpp
)
target_include_directories(DrakarEngine PUBLIC include)
target_include_directories(DrakarEngine PUBLIC assets)   # game scripts: "scripts/PlayerScript.h"
target_link_libraries(DrakarEngine PUBLIC glad glfw glm imgui)
target_link_libraries(DrakarEngine PRIVATE tinygltf)
target_compile_options(DrakarEngine PRIVATE -Wall -Wextra)

# testing executable
add_executable(Testing testing.cpp)
target_link_libraries(Testing PRIVATE glfw glad)
target_link_libraries(Testing PRIVATE DrakarEngine)
target_link_libraries(Testing PRIVATE ryml)   # reads .gobj and .scn files, moves to the engine with the loader

add_custom_command(TARGET Testing POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:Testing>/assets)

add_executable(DrakarLite main.cpp)
target_link_libraries(DrakarLite PRIVATE DrakarEngine)

# cmake -B build                # re-configure (the generator is already cached in build/)
# cmake --build build -j        # build everything
# .\build\Testing.exe           # run

# Remove-Item -Recurse -Force build #clean up build
# cmake -B build -G "MinGW Makefiles"
# cmake --build build -j

# linux build
# sudo apt install build-essential cmake xorg-dev libwayland-dev libxkbcommon-dev wayland-protocols libgl1-mesa-dev
# cmake -B build
# cmake --build build -j
# cd build && ./Testing