## @file TactikSDLEditor.cmake
## @brief Collects the editor and readonly Label only if the SDL platform and text stack are available.
include_guard(GLOBAL)
get_filename_component(TACTIK_SDL_EDITOR_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

## @brief Creates a normal or test version of the text SDL controller.
## @param target Name of the static library to be created.
## @param platform The target of the SDL service with the corresponding common/verified allocator.
## @param source The name of the C99 implementation file in src/platform.
## @return returns nothing; creates a C99 target without new external dependencies.
function(tactik_add_sdl_text_control target platform source)
    add_library(${target} STATIC
        "${TACTIK_SDL_EDITOR_ROOT}/src/platform/${source}")
    target_link_libraries(${target} PUBLIC ${platform} tactik::text)
    target_include_directories(${target} PUBLIC
        "$<BUILD_INTERFACE:${TACTIK_SDL_EDITOR_ROOT}/src/platform>")
    target_compile_features(${target} PUBLIC c_std_99)
    set_target_properties(${target} PROPERTIES C_EXTENSIONS OFF)
    if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /W4 /utf-8 /GS)
        if(TACTIK_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -fstack-protector-strong)
        if(TACTIK_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

tactik_add_sdl_text_control(tactik_sdl_editor tactik_sdl_platform tkui_sdl_edit_control.c)
add_library(tactik::sdl_editor ALIAS tactik_sdl_editor)
tactik_add_sdl_text_control(tactik_sdl_label tactik_sdl_platform tkui_sdl_label.c)
add_library(tactik::sdl_label ALIAS tactik_sdl_label)
if(BUILD_TESTING)
    tactik_add_sdl_text_control(tactik_sdl_editor_test tactik_sdl_platform_test tkui_sdl_edit_control.c)
    tactik_add_sdl_text_control(tactik_sdl_label_test tactik_sdl_platform_test tkui_sdl_label.c)
endif()
