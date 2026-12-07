## @file PatchSDLWayland.cmake
## @brief Integrate the Wayland shared-memory framebuffer with pinned SDL 3.2.30.

## @brief Apply one unambiguous source replacement. Repeated configuration is safe.
## @param path Required path to the SDL source file to patch.
## @param previous Nonempty source fragment expected exactly once.
## @param replacement Complete replacement used to identify an already patched source.
## @return No return value. Unexpected source contents cause a fatal error before writing.
function(tactik_sdl_wayland_replace path previous replacement)
    file(READ "${path}" contents)
    # Cached SDL trees can contain an earlier translation of the same patch comment.
    string(REGEX REPLACE "/\\*[^*]*\\*/" "" existing_code "${contents}")
    string(REGEX REPLACE "/\\*[^*]*\\*/" "" replacement_code "${replacement}")
    string(FIND "${existing_code}" "${replacement_code}" patched)
    if(NOT patched LESS 0)
        return()
    endif()
    string(FIND "${contents}" "${previous}" found)
    if(found LESS 0)
        message(FATAL_ERROR "Pinned SDL Wayland source differs from expected 3.2.30: ${path}")
    endif()
    string(REPLACE "${previous}" "" remainder "${contents}")
    string(LENGTH "${contents}" original_length)
    string(LENGTH "${remainder}" remaining_length)
    string(LENGTH "${previous}" expected_length)
    math(EXPR removed_length "${original_length} - ${remaining_length}")
    if(NOT removed_length EQUAL expected_length)
        message(FATAL_ERROR "Ambiguous SDL Wayland patch location: ${path}")
    endif()
    string(REPLACE "${previous}" "${replacement}" contents "${contents}")
    file(WRITE "${path}" "${contents}")
endfunction()

## @brief Adds in CPU Representing Wayland without changing public ABI SDL.
## @param source Mandatory catalogue of fixed source SDL 3.2.30; not NULL.
## @return Does not return anything; only changes the source build under file lock.
function(tactik_patch_sdl_wayland source)
    file(LOCK "${source}/.tactik-wayland-patch.lock" GUARD FUNCTION TIMEOUT 30)
    file(READ "${source}/include/SDL3/SDL_version.h" version_header)
    foreach(version IN ITEMS "MAJOR;3" "MINOR;2" "MICRO;30")
        list(GET version 0 field)
        list(GET version 1 expected)
        if(NOT version_header MATCHES "#define SDL_${field}_VERSION[ \t]+${expected}([\r\n]|$)")
            message(FATAL_ERROR "The Wayland SHM backport requires the pinned SDL 3.2.30 source")
        endif()
    endforeach()
    set(wayland "${source}/src/video/wayland")
    tactik_sdl_wayland_replace("${wayland}/SDL_waylandwindow.h"
        "    struct wl_egl_window *egl_window;"
        "    struct Tactik_WaylandFramebuffer *tactik_framebuffer;\n    struct wl_egl_window *egl_window;")
    tactik_sdl_wayland_replace("${wayland}/SDL_waylandvideo.c"
        "#include \"SDL_waylandwindow.h\""
        "#include \"SDL_waylandwindow.h\"\n#include \"SDL_waylandframebuffer_tactik.h\"")
    tactik_sdl_wayland_replace("${wayland}/SDL_waylandvideo.c"
        "    device->CreateSDLWindow = Wayland_CreateWindow;"
        [=[    /* Tactik UI: native SHM backported from upstream SDL 8167913. */
    device->CreateWindowFramebuffer = Tactik_WaylandCreateFramebuffer;
    device->UpdateWindowFramebuffer = Tactik_WaylandUpdateFramebuffer;
    device->DestroyWindowFramebuffer = Tactik_WaylandDestroyFramebuffer;
    device->CreateSDLWindow = Wayland_CreateWindow;]=])
    # SDL 3.2 prefers texture even if there is a native callback;
    # explicit SDL_FRAMEBUFFER_ACCELERATION=1 maintains the diagnostic accelerated pathway.
    tactik_sdl_wayland_replace("${source}/src/video/SDL_video.c"
        "#ifdef SDL_PLATFORM_LINUX\n        // On WSL,"
        [=[#ifdef SDL_PLATFORM_LINUX
        /* Tactik UI: CPU-Wayland surfaces are used SHM without loading Mesa. */
        if (_this->CreateWindowFramebuffer && SDL_strcmp(_this->name, "wayland") == 0)
        {
            attempt_texture_framebuffer = false;
        }
        // On WSL,]=])
    configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/sdl/SDL_waylandframebuffer_tactik.h"
        "${wayland}/SDL_waylandframebuffer_tactik.h" COPYONLY)
endfunction()
