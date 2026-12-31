# what goes in the SDK, and where. "cmake --install" makes the folder, "cpack" makes the zip. See docs/sdk.md

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX ${CMAKE_SOURCE_DIR}/dist/DrakarLiteSDK CACHE PATH "" FORCE)
endif()

# the libraries. On Windows a game links the small .dll.a files in lib and runs with the .dll files in bin
# Linux only has the .so, for both
install(TARGETS DrakarEngine glfw glad imgui
    RUNTIME DESTINATION sdk/bin
    LIBRARY DESTINATION sdk/bin
    ARCHIVE DESTINATION sdk/lib)

# every header of the engine, and those of the libraries a script or panel can use
set(VENDOR ${CMAKE_SOURCE_DIR}/vendor)
install(DIRECTORY include/ DESTINATION sdk/include)
install(DIRECTORY ${VENDOR}/glm/glm ${VENDOR}/glad/glad ${VENDOR}/glad/KHR ${VENDOR}/GLFW/include/GLFW
    DESTINATION sdk/include
    FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp" PATTERN "*.inl")
install(FILES ${VENDOR}/imgui-docking/imgui.h ${VENDOR}/imgui-docking/imgui_internal.h ${VENDOR}/imgui-docking/imconfig.h
    DESTINATION sdk/include)

# how a game uses all that. It gets the compiler version and the options from this build
string(REGEX MATCH "^[0-9]+" DRAKAR_GCC ${CMAKE_CXX_COMPILER_VERSION})
configure_file(${CMAKE_SOURCE_DIR}/sdk/DrakarSDK.cmake.in ${CMAKE_BINARY_DIR}/DrakarSDK.cmake @ONLY)
install(FILES ${CMAKE_BINARY_DIR}/DrakarSDK.cmake main.cpp DESTINATION sdk)

install(DIRECTORY docs/ DESTINATION sdk/docs)

# their licenses ask to come along with the libraries
install(FILES ${VENDOR}/GLFW/LICENSE.md                         DESTINATION sdk/licenses RENAME GLFW.md)
install(FILES ${VENDOR}/imgui-docking/LICENSE.txt               DESTINATION sdk/licenses RENAME imgui.txt)
install(FILES ${VENDOR}/glm/copying.txt                         DESTINATION sdk/licenses RENAME glm.txt)
install(FILES ${VENDOR}/rapidyaml/LICENSE.txt                   DESTINATION sdk/licenses RENAME rapidyaml.txt)
install(FILES ${VENDOR}/rapidyaml/ext/c4core/LICENSE.txt        DESTINATION sdk/licenses RENAME c4core.txt)
install(FILES ${VENDOR}/tinyglTF/tinygltf-release/LICENSE       DESTINATION sdk/licenses RENAME tinygltf.txt)

# the start of a game, next to sdk/. These files belong to whoever makes the game
install(DIRECTORY app assets DESTINATION .)
install(FILES sdk/game/CMakeLists.txt DESTINATION .)
install(FILES sdk/game/gitignore DESTINATION . RENAME .gitignore)

set(CPACK_PACKAGE_FILE_NAME DrakarLiteSDK-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME})
if(WIN32)
    set(CPACK_GENERATOR ZIP)
else()
    set(CPACK_GENERATOR TGZ)
endif()
include(CPack)
