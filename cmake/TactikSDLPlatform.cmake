## @file TactikSDLPlatform.cmake
## @brief Collects experimental SDL service, input, and CPU canvas independently of running tests.
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/TactikCore.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/TactikSDL.cmake")
get_filename_component(TACTIK_SDL_PLATFORM_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

# Desktop adapters are not required: SDL and the kernel work without GIO and X11/XCB headers as well.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    option(TACTIK_BUILD_GSETTINGS "Read GNOME accessibility preferences with optional GIO" ON)
    if(TACTIK_BUILD_GSETTINGS)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(TACTIK_GIO QUIET IMPORTED_TARGET "gio-2.0>=2.40")
        endif()
    endif()
    option(TACTIK_BUILD_X11_POINTER_TARGET "Build native X11 captured pointer hit testing" ON)
    if(TACTIK_BUILD_X11_POINTER_TARGET)
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(TACTIK_X11_DRAG QUIET IMPORTED_TARGET x11 xcb)
        endif()
    endif()
endif()

## @brief Creates an SDL library with a common or test allocator.
## @param target Name of the target to be created.
## @param core Common kernel target; the test version contains a memory failure simulator.
## @return Returns nothing; creates a target with identical sources and strict C99 flags.
function(tactik_add_sdl_platform target core)
    add_library(${target} STATIC
        "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_sdl.c"
        "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_sdl_system.c"
        "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_sdl_loop.c"
        "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_sdl_preferences.c"
        "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_sdl_input.c"
        "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_sdl_edit.c"
        "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_sdl_edit_session.c"
        "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_sdl_canvas.c")
    target_link_libraries(${target} PUBLIC ${core} SDL3::SDL3)
    if(WIN32)
        target_link_libraries(${target} PRIVATE comctl32)
    endif()
    if(TACTIK_BUILD_GSETTINGS AND TARGET PkgConfig::TACTIK_GIO)
        target_sources(${target} PRIVATE
            "${TACTIK_SDL_PLATFORM_ROOT}/src/platform/tkui_gsettings_preferences.c")
        target_link_libraries(${target} PRIVATE PkgConfig::TACTIK_GIO)
        target_compile_definitions(${target} PRIVATE TACTIK_SDL_GSETTINGS=1)
    endif()
    if(TACTIK_BUILD_X11_POINTER_TARGET AND TARGET PkgConfig::TACTIK_X11_DRAG)
        target_link_libraries(${target} PRIVATE PkgConfig::TACTIK_X11_DRAG m)
        target_compile_definitions(${target} PRIVATE TACTIK_SDL_X11_POINTER_TARGET=1)
    endif()
    target_include_directories(${target} PUBLIC
        "$<BUILD_INTERFACE:${TACTIK_SDL_PLATFORM_ROOT}/src/platform>")
    target_compile_features(${target} PUBLIC c_std_99)
    set_target_properties(${target} PROPERTIES C_EXTENSIONS OFF)
    if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /W4 /utf-8 /GS)
        if(TACTIK_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -fstack-protector-strong)
        if(TACTIK_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

# This is the target for add_subdirectory; the installed GUI package remains the Windows backend.
tactik_add_sdl_platform(tactik_sdl_platform tactik_core)
add_library(tactik::sdl_platform ALIAS tactik_sdl_platform)
if(BUILD_TESTING)
    tactik_add_sdl_platform(tactik_sdl_platform_test tactik_core_test)
endif()
