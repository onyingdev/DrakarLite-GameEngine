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

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_BUILD_RPATH_USE_ORIGIN ON)

add_subdirectory(vendor)

# components and scripts put themselves in the engine's list, so a new .cpp in these folders is all it takes
file(GLOB ENGINE_COMPONENTS CONFIGURE_DEPENDS src/Components/*.cpp src/Core/Assets/Scripts/*.cpp)
file(GLOB_RECURSE GAME_SCRIPTS CONFIGURE_DEPENDS assets/scripts/*.cpp)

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
    src/Core/Services/GLFWGamepad.cpp
    src/Core/Services/GLFWKeyboard.cpp
    src/Core/Services/GLFWMouse.cpp
    src/Editor/Editor.cpp
    src/Editor/Panels/GamePanel.cpp
    src/Editor/Panels/InspectorPanel.cpp
    src/Editor/Panels/SceneTreePanel.cpp
    src/Editor/Panels/StatsPanel.cpp
    src/Render/GL/GLFWWindow.cpp
    src/Render/GL/OpenGLRenderer.cpp
    src/Render/GL/GLMaterials.cpp
    src/Render/GL/GLModel.cpp
    src/Render/GL/GLShader.cpp
    src/Render/Assets/GLTFLoader.cpp
)
target_include_directories(DrakarEngine PUBLIC include)
target_link_libraries(DrakarEngine PUBLIC glad glfw glm imgui)

find_package(OpenMP REQUIRED COMPONENTS CXX)
target_link_libraries(DrakarEngine PUBLIC OpenMP::OpenMP_CXX)

target_link_libraries(DrakarEngine PRIVATE tinygltf ryml)
target_compile_options(DrakarEngine PRIVATE -Wall -Wextra)

add_library(GameScripts OBJECT ${GAME_SCRIPTS})
target_include_directories(GameScripts PUBLIC assets)
target_link_libraries(GameScripts PRIVATE DrakarEngine)

add_executable(DrakarLite main.cpp)
target_link_libraries(DrakarLite PRIVATE DrakarEngine GameScripts)

add_custom_command(TARGET DrakarLite POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:DrakarLite>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/app $<TARGET_FILE_DIR:DrakarLite>/app)

# cmake -B build                # re-configure (the generator is already cached in build/)
# cmake --build build -j        # build everything
# .\build\DrakarLite.exe        # run

# Remove-Item -Recurse -Force build #clean up build
# cmake -B build -G "MinGW Makefiles"
# cmake --build build -j

# linux build
# sudo apt install build-essential cmake xorg-dev libwayland-dev libxkbcommon-dev wayland-protocols libgl1-mesa-dev
# cmake -B build
# cmake --build build -j
# cd build && ./DrakarLite