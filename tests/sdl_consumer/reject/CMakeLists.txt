## @file CMakeLists.txt
## @brief Checks for a correct QUIET find_package failure for an incompatible SDL consumer.
## @param TACTIK_REJECT_KIND runtime, component or dependency; default is runtime.
## @return Configuration is successful only if TactikUI_FOUND=FALSE is expected.
cmake_minimum_required(VERSION 3.20)
project(TactikSDLRejectedConsumer LANGUAGES C CXX)
set(TACTIK_REJECT_KIND runtime CACHE STRING "Expected package rejection")
if(TACTIK_REJECT_KIND STREQUAL "runtime")
    set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
elseif(TACTIK_REJECT_KIND STREQUAL "dependency")
    set(CMAKE_DISABLE_FIND_PACKAGE_SDL3 TRUE)
endif()
if(TACTIK_REJECT_KIND STREQUAL "component")
    find_package(TactikUI CONFIG QUIET COMPONENTS missing_component)
else()
    find_package(TactikUI CONFIG QUIET COMPONENTS sdl)
endif()
if(TactikUI_FOUND)
    message(FATAL_ERROR "The incompatible consumer unexpectedly found TactikUI")
endif()
message(STATUS "Expected package rejection: ${TactikUI_NOT_FOUND_MESSAGE}")
