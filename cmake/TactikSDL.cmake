## @file TactikSDL.cmake
## @brief Mounts the patched SDL3 archive or an explicitly selected system package.
include_guard(GLOBAL)

# The fixed build includes CPU Wayland and Windows clipboard fixes.
# System SDL remains the clear choice of the integrator with its own qualification of dependencies.
option(TACTIK_USE_SYSTEM_SDL "Use an externally maintained SDL3 instead of the patched archive" OFF)
if(TACTIK_USE_SYSTEM_SDL)
    find_package(SDL3 3.2.10 CONFIG REQUIRED)
else()
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    set(TACTIK_SDL_ARCHIVE
        "https://codeload.github.com/libsdl-org/SDL/tar.gz/f5e5f6588921eed3d7d048ce43d9eb1ff0da0ffc"
        CACHE STRING "Pinned SDL3 archive URL or local archive path")
    set(tactik_sdl_archive "${TACTIK_SDL_ARCHIVE}")
    if(EXISTS "${tactik_sdl_archive}")
        # ExternalProject generates the CMake source; Windows backslash should not be escape.
        get_filename_component(tactik_sdl_archive "${tactik_sdl_archive}" ABSOLUTE)
        file(TO_CMAKE_PATH "${tactik_sdl_archive}" tactik_sdl_archive)
    endif()
    set(SDL_SHARED OFF CACHE BOOL "Build SDL shared library" FORCE)
    set(SDL_STATIC ON CACHE BOOL "Build SDL static library" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "Build SDL test library" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "Build SDL tests" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "Build SDL examples" FORCE)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # dlclose libX11 loses global Xrm/locale caches on every SDL_Quit.
        # Direct linking of system .so files saves caches between init/quit; SDL export
        # passes X11 dependencies to external consumers of the installed package.
        set(SDL_X11_SHARED OFF CACHE BOOL "Keep X11 libraries linked across SDL init/quit" FORCE)
        set(SDL_X11_SHARED OFF)
    endif()
    # The archive does not contain .git: git_describe otherwise reads the revision of the parent Tactik UI repository.
    set(tactik_sdl_revision "SDL-3.2.30-f5e5f6588921eed3d7d048ce43d9eb1ff0da0ffc")
    if(WIN32)
        string(APPEND tactik_sdl_revision "-tactik-clipboard1")
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        string(APPEND tactik_sdl_revision "-tactik-wayland-shm1")
    endif()
    set(SDL_REVISION "${tactik_sdl_revision}"
        CACHE STRING "Revision of the pinned SDL archive" FORCE)
    if(TACTIK_INSTALL_SDL)
        # The official SDL export also transfers the archive's transitive system dependencies.
        set(SDL_INSTALL ON CACHE BOOL "Install bundled SDL with the SDL package" FORCE)
        set(SDL_INSTALL ON)
        set(SDL_RELOCATABLE ON CACHE BOOL "Keep installed SDL targets relocatable" FORCE)
        set(SDL_RELOCATABLE ON)
        set(SDL_INSTALL_CMAKEDIR_ROOT "${CMAKE_INSTALL_LIBDIR}/cmake/SDL3"
            CACHE STRING "SDL package directory" FORCE)
    endif()
    # The interface requires windows and input; multimedia subsystems are not included.
    foreach(subsystem AUDIO CAMERA GPU HAPTIC HIDAPI JOYSTICK POWER SENSOR)
        set(SDL_${subsystem} OFF CACHE BOOL "Unused SDL subsystem" FORCE)
    endforeach()
    if(WIN32)
        # Windows displays the CPU surface via GDI; Linux keeps the renderer for explicit selection.
        foreach(subsystem RENDER OPENGL OPENGLES VULKAN)
            set(SDL_${subsystem} OFF CACHE BOOL "Unused SDL Windows graphics subsystem" FORCE)
        endforeach()
    endif()
    FetchContent_Declare(tactik_sdl
        URL "${tactik_sdl_archive}"
        URL_HASH SHA256=7f80bce51b7179bab472e75b90ce8ac06b162b3da8e19feadecee5acea07dbfb)
    FetchContent_MakeAvailable(tactik_sdl)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # Also runs for FETCHCONTENT_SOURCE_DIR and on reconfiguration.
        include("${CMAKE_CURRENT_LIST_DIR}/PatchSDLWayland.cmake")
        tactik_patch_sdl_wayland("${tactik_sdl_SOURCE_DIR}")
    endif()
    if(WIN32)
        # The fix also applies to explicit FETCHCONTENT_SOURCE_DIR that skips PATCH_COMMAND.
        include("${CMAKE_CURRENT_LIST_DIR}/PatchSDLClipboard.cmake")
        tactik_patch_sdl_clipboard("${tactik_sdl_SOURCE_DIR}")
        include("${CMAKE_CURRENT_LIST_DIR}/PatchSDLDialog.cmake")
        tactik_patch_sdl_dialog("${tactik_sdl_SOURCE_DIR}")
        set(TACTIK_SDL_CLIPBOARD_SOURCE
            "${tactik_sdl_SOURCE_DIR}/src/video/windows/SDL_windowsclipboard.c")
    endif()
endif()
