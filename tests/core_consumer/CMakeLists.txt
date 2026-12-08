## @file CMakeLists.txt
## @brief Checks the installed port kernel from individual C99/C++14 applications.
cmake_minimum_required(VERSION 3.20)
project(TactikCoreConsumer LANGUAGES C CXX)
include(CTest)

# The check refers only to the installed export, without the add_subdirectory sources.
find_package(TactikUI CONFIG REQUIRED COMPONENTS core)

if(WIN32 AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

add_executable(tactik_core_consumer_c main.c)
target_link_libraries(tactik_core_consumer_c PRIVATE tactik::core)
target_compile_definitions(tactik_core_consumer_c PRIVATE
    TACTIK_EXPECTED_VERSION="${TactikUI_VERSION}"
    TACTIK_EXPECTED_MAJOR=${TactikUI_VERSION_MAJOR}
    TACTIK_EXPECTED_MINOR=${TactikUI_VERSION_MINOR}
    TACTIK_EXPECTED_PATCH=${TactikUI_VERSION_PATCH})
set_target_properties(tactik_core_consumer_c PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)

add_executable(tactik_core_consumer_cpp main.cpp)
target_link_libraries(tactik_core_consumer_cpp PRIVATE tactik::core)
set_target_properties(tactik_core_consumer_cpp PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

foreach(consumer IN ITEMS tactik_core_consumer_c tactik_core_consumer_cpp)
    if(MSVC)
        target_compile_options(${consumer} PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(${consumer} PRIVATE
            -Wall -Wextra -Wpedantic -Werror -pedantic-errors)
    endif()
endforeach()

add_test(NAME core_consumer_c COMMAND tactik_core_consumer_c)
add_test(NAME core_consumer_cpp COMMAND tactik_core_consumer_cpp)
