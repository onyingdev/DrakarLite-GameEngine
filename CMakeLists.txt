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
set(CMAKE_INSTALL_RPATH "$ORIGIN")                        # the same for the ones in the SDK

# the SDK: the ready-made engine, to make games in a folder of their own. How to make and use it is in docs/sdk.md
option(DRAKAR_SDK "Make the SDK instead of the programs in this folder" OFF)
set(DRAKAR_CPU x86-64-v3 CACHE STRING "Oldest processors the SDK works on. v3 = from about 2013-2015, x86-64-v2 = from about 2009 but slower")

# before vendor, so the libraries get it too
if(DRAKAR_SDK)
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Release)   # -O3
    endif()

    # maths without errno and without floating point signals, nobody here reads those. The results stay the same
    # not -ffast-math: that one breaks infinity, and Collision uses it
    set(DRAKAR_OPTIMISE -fno-math-errno -fno-trapping-math)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64")
        list(APPEND DRAKAR_OPTIMISE -march=${DRAKAR_CPU})
    endif()
    if(WIN32)
        # GCC on Windows doesn't always line up its stack for v3's big registers, and then a program crashes. This makes that harmless
        list(APPEND DRAKAR_OPTIMISE -Wa,-muse-unaligned-vector-move)
    else()
        list(APPEND DRAKAR_OPTIMISE -fno-semantic-interposition)   # lets a .so inline its own functions, a .dll always does
    endif()
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:${DRAKAR_OPTIMISE}>")
    add_link_options(-s)   # smaller files, without the names a debugger uses
endif()

add_subdirectory(vendor)

# components and scripts put themselves in the engine's list, so a new .cpp in these folders is all it takes
# CONFIGURE_DEPENDS: every build looks for new files
file(GLOB ENGINE_COMPONENTS CONFIGURE_DEPENDS src/Components/*.cpp src/Core/Assets/Scripts/*.cpp)
file(GLOB_RECURSE GAME_SCRIPTS CONFIGURE_DEPENDS assets/scripts/*.cpp)

# shared (.dll / .so), so the programs and later the compiled scripts all use the same engine
add_library(DrakarEngine SHARED
    ${ENGINE_COMPONENTS}
    src/Core/Config/EngineSettings.cpp
    src/Core/Collision.cpp
    src/Core/FileManager.cpp
    src/Core/InputManager.cpp
    src/Core/Yaml.cpp
    src/Core/engine.cpp
    src/Core/Scene/ComponentTypes.cpp
    src/Core/Scene/EntityObjects.cpp
    src/Core/Scene/Object.cpp
    src/Core/Scene/Scene.cpp
    src/Core/Scene/SceneFiles.cpp
    src/Core/Services/GLFWKeyboard.cpp
    src/Core/Services/GLFWMouse.cpp
    src/Editor/Editor.cpp
    src/Editor/Panels/GamePanel.cpp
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
target_link_libraries(DrakarEngine PUBLIC glad glfw glm imgui)

# several threads for the entities. Part of GCC, on Windows and Linux
# PUBLIC: parallelFor is in a header, so the scripts need it too
find_package(OpenMP REQUIRED COMPONENTS CXX)
target_link_libraries(DrakarEngine PUBLIC OpenMP::OpenMP_CXX)

target_link_libraries(DrakarEngine PRIVATE tinygltf ryml)
target_compile_options(DrakarEngine PRIVATE -Wall -Wextra)

if(DRAKAR_SDK)
    # the code that runs every frame is compiled as one big file, so the compiler can inline from one .cpp into another
    # don't turn on LTO for this: on Windows the linker then lists every function of the .dll as data, and a game crashes when it starts
    set_source_files_properties(${ENGINE_COMPONENTS}
        src/Core/Collision.cpp
        src/Core/Scene/EntityObjects.cpp
        src/Core/Scene/Object.cpp
        src/Core/Scene/Scene.cpp
        PROPERTIES UNITY_GROUP everyFrame)
    set_target_properties(DrakarEngine PROPERTIES UNITY_BUILD ON UNITY_BUILD_MODE GROUP)

    include(sdk/package.cmake)
    return()   # the programs below are for working on the engine itself
endif()

# the game's scripts, compiled once and put in both programs. The engine doesn't know them
# OBJECT: in a STATIC library the linker would throw them away, because nothing calls them by name
add_library(GameScripts OBJECT ${GAME_SCRIPTS})
target_include_directories(GameScripts PUBLIC assets)    # "scripts/PlayerScript.h"
target_link_libraries(GameScripts PRIVATE DrakarEngine)

# testing executable
add_executable(Testing testing.cpp)
target_link_libraries(Testing PRIVATE glfw glad)
target_link_libraries(Testing PRIVATE DrakarEngine GameScripts)
target_link_libraries(Testing PRIVATE ryml)   # to try out new YAML files here, keep it after the engine

add_custom_command(TARGET Testing POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:Testing>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/app $<TARGET_FILE_DIR:Testing>/app)       

add_executable(DrakarLite main.cpp)
target_link_libraries(DrakarLite PRIVATE DrakarEngine GameScripts)

# cmake -B build                # re-configure (the generator is already cached in build/)
# cmake --build build -j        # build everything
# .\build\Testing.exe           # run

# Remove-Item -Recurse -Force build #clean up build
# cmake -B build -G "MinGW Makefiles"
# cmake --build build -j

# cmake -B build-sdk -G "MinGW Makefiles" -DDRAKAR_SDK=ON   # the SDK, see docs/sdk.md

# linux build
# sudo apt install build-essential cmake xorg-dev libwayland-dev libxkbcommon-dev wayland-protocols libgl1-mesa-dev
# cmake -B build
# cmake --build build -j
# cd build && ./Testing