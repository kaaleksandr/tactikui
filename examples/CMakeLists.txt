## @file CMakeLists.txt
## @brief Builds the public examples against an installed Tactik UI SDK.
cmake_minimum_required(VERSION 3.20)
project(TactikUIExamples LANGUAGES C CXX)

find_package(TactikUI 0.2 CONFIG REQUIRED COMPONENTS ui ui_cpp)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(TACTIK_EXAMPLE_TARGET "" CACHE STRING "Example target to build, or empty for all SDK examples")
set(TACTIK_EXAMPLES_FROM_SDK ON)
set(TACTIK_BUILD_SDL_APP_TEXT ON)
set(BUILD_TESTING OFF)
include(../cmake/TactikCompileOptions.cmake)
include(../cmake/TactikSDLExamples.cmake)
