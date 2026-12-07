## @file TactikIMEAcceptance.cmake
## @brief A separate scene of the current IME; the interactive wait is not part of the normal CTest.
if(NOT TACTIK_BUILD_SDL_APP_TEXT)
    message(FATAL_ERROR "IME acceptance requires TACTIK_BUILD_SDL_APP_TEXT=ON")
endif()
add_executable(tactik_ime_acceptance tests/portability/ime_acceptance.c)
target_link_libraries(tactik_ime_acceptance PRIVATE tactik::sdl_app SDL3::SDL3)
tactik_compile_options(tactik_ime_acceptance)
if(WIN32)
    # The console saves the audit log; the PE saves the minimum version of Windows 7.
    if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_link_options(tactik_ime_acceptance PRIVATE /SUBSYSTEM:CONSOLE,6.01 /MANIFEST:EMBED)
    else()
        target_link_options(tactik_ime_acceptance PRIVATE
            "LINKER:SHELL:/SUBSYSTEM:CONSOLE,6.01" "LINKER:/MANIFEST:EMBED")
    endif()
endif()
