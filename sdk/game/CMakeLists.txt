# your game. This file is yours, change what you want
# everything of the engine is in sdk/. For a newer engine, replace that folder
#
# cmake -B build -G "MinGW Makefiles"     # Linux: cmake -B build
# cmake --build build -j
# .\build\MyGame.exe                      # from this folder, so it uses the real app/ and assets/
#
# cmake --install build --prefix dist     # the game to give to players: copy dist/ anywhere and it runs
cmake_minimum_required(VERSION 3.25)
project(MyGame LANGUAGES CXX)

include(sdk/DrakarSDK.cmake)

# CONFIGURE_DEPENDS: every build looks for new scripts
file(GLOB_RECURSE GAME_SCRIPTS CONFIGURE_DEPENDS assets/scripts/*.cpp)

add_executable(MyGame sdk/main.cpp ${GAME_SCRIPTS})
target_include_directories(MyGame PRIVATE assets)    # "scripts/PlayerScript.h"
target_link_libraries(MyGame PRIVATE DrakarEngine)

# the engine's libraries next to the program
add_custom_command(TARGET MyGame POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DRAKAR_RUNTIME} $<TARGET_FILE_DIR:MyGame>
    VERBATIM)

# the folder for players, without the source code of the scripts
install(TARGETS MyGame DESTINATION .)
install(FILES ${DRAKAR_RUNTIME} DESTINATION .)
install(DIRECTORY app assets DESTINATION . PATTERN "*.cpp" EXCLUDE PATTERN "*.h" EXCLUDE)
