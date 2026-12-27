# GLFW
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
# shared (.dll / .so), so the engine and the programs use one copy. GLFW remembers its windows, two copies wouldn't know each other's
set(GLFW_LIBRARY_TYPE SHARED CACHE STRING "" FORCE)
add_subdirectory(GLFW SYSTEM) # target: glfw

# GLAD
# shared for the same reason: it holds the OpenGL functions, loaded once for everyone
add_library(glad SHARED glad/glad.c)
target_compile_definitions(glad PUBLIC GLAD_GLAPI_EXPORT PRIVATE GLAD_GLAPI_EXPORT_BUILD)
target_link_libraries(glad PRIVATE ${CMAKE_DL_LIBS})   # glad uses dlopen on Linux, empty on Windows
target_include_directories(glad SYSTEM PUBLIC glad) # include <glad/glad.h>

# glm
add_library(glm INTERFACE)
target_include_directories(glm SYSTEM INTERFACE glm) # include <glm/glm.hpp>

# stb image
add_library(stb INTERFACE)
target_include_directories(stb SYSTEM INTERFACE stb)

# nlohmann json
add_library(nlohmann_json INTERFACE)
target_include_directories(nlohmann_json SYSTEM INTERFACE json)  # #include <nlohmann/json.hpp>

# tinygltf (model loader)
add_library(tinygltf INTERFACE)
target_include_directories(tinygltf SYSTEM INTERFACE tinyglTF/tinygltf-release)
target_link_libraries(tinygltf INTERFACE nlohmann_json stb)

# rapidyaml
set(RYML_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(rapidyaml SYSTEM)                 # target: ryml
# they end up inside the engine's shared library, Linux only allows that with this on
set_target_properties(ryml c4core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Dear ImGUI + GLFW/Opengl3D backends
set(IMGUI_DIR imgui-docking)
# shared for the same reason as GLFW: it remembers its windows, and the engine, programs and scripts must see the same ones
add_library(imgui SHARED
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui SYSTEM PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(imgui PUBLIC glfw)
target_link_libraries(imgui PRIVATE ${CMAKE_DL_LIBS})   # it loads OpenGL by itself, needs dlopen on Linux
if(WIN32)
    target_link_libraries(imgui PRIVATE imm32)          # typing in Asian languages
endif()

# ImGuizmo
add_library(imguizmo STATIC ImGuizmo-1.10/src/ImGuizmo.cpp)
target_include_directories(imguizmo SYSTEM PUBLIC ImGuizmo-1.10/src)
target_link_libraries(imguizmo PUBLIC imgui)

# imgui-node editor (not used for now)
# set(NODE_DIR imgui-node-editor-0.9.3)
# add_library(imgui_node_editor STATIC
#     ${NODE_DIR}/crude_json.cpp
#     ${NODE_DIR}/imgui_canvas.cpp
#     ${NODE_DIR}/imgui_node_editor.cpp
#     ${NODE_DIR}/imgui_node_editor_api.cpp
# )
# target_include_directories(imgui_node_editor SYSTEM PUBLIC ${NODE_DIR})
# target_link_libraries(imgui_node_editor PUBLIC imgui)

# tinyfiledialogs (native OS window file explore)
add_library(tinyfiledialogs STATIC tinyfiledialogs/tinyfiledialogs.c)
target_include_directories(tinyfiledialogs SYSTEM PUBLIC tinyfiledialogs)
if(WIN32)
    target_link_libraries(tinyfiledialogs PRIVATE comdlg32 ole32)
endif()