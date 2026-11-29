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

add_subdirectory(vendor)