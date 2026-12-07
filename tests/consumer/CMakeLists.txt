## @file CMakeLists.txt
## @brief Checks the installed package from individual C99/C++14 users with a normal CRT.
cmake_minimum_required(VERSION 3.20)
project(TactikUIConsumer LANGUAGES C CXX)

find_package(TactikUI 0.2 CONFIG REQUIRED)

# The usual console targets store mainCRTStartup and cookie initialization by CRT.
add_executable(tactik_consumer main.cpp)
target_link_libraries(tactik_consumer PRIVATE tactik::ui_cpp)
set_target_properties(tactik_consumer PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

add_executable(tactik_consumer_c main.c)
target_link_libraries(tactik_consumer_c PRIVATE tactik::ui)
set_target_properties(tactik_consumer_c PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)

# Identical CRTs, security flags and map files are checked separately for each user.
foreach(consumer IN ITEMS tactik_consumer tactik_consumer_c)
    set_target_properties(${consumer} PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreaded)
    target_compile_definitions(${consumer} PRIVATE UNICODE _UNICODE)
    if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC" OR MSVC)
        target_compile_options(${consumer} PRIVATE /W4 /WX /utf-8 /GS)
        target_link_options(${consumer} PRIVATE
            /DYNAMICBASE
            /NXCOMPAT
            /SUBSYSTEM:CONSOLE,6.01
            "/MAP:${CMAKE_CURRENT_BINARY_DIR}/${consumer}.map")
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        target_compile_options(${consumer} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Werror
            -fstack-protector-strong)
        target_link_options(${consumer} PRIVATE
            -fuse-ld=lld
            "LINKER:/DYNAMICBASE"
            "LINKER:/NXCOMPAT"
            "LINKER:SHELL:/SUBSYSTEM:CONSOLE,6.01"
            "LINKER:/MAP:${CMAKE_CURRENT_BINARY_DIR}/${consumer}.map")
    else()
        message(FATAL_ERROR "This smoke check expects the Windows MSVC ABI and Clang or MSVC.")
    endif()
endforeach()
