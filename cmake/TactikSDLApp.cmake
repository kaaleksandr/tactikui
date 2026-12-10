## @file TactikSDLApp.cmake
## @brief Basic public SDL C ABI and explicitly included text components.
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/TactikSDLPlatform.cmake")
get_filename_component(TACTIK_SDL_APP_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(TACTIK_BUILD_SDL_APP_TEXT)
    if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
        include("${CMAKE_CURRENT_LIST_DIR}/TactikAccessibility.cmake")
    endif()
    # The base target remains C99 without text/catalog; dependencies are only included by explicit choice.
    include("${CMAKE_CURRENT_LIST_DIR}/TactikText.cmake")
    if(TARGET tactik_font_locator)
        include("${CMAKE_CURRENT_LIST_DIR}/TactikSystemText.cmake")
    endif()
endif()

## @brief Creates a regular or test version of a public SDL application.
## @param target Name of the static library to be created.
## @param platform The target of the SDL service with a regular or a test allocator.
## @return returns nothing; the native ui and sdl_app targets are assigned different C ABI backends.
function(tactik_add_sdl_app target platform)
    add_library(${target} STATIC
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_chart.c"
        "${TACTIK_SDL_APP_ROOT}/src/core/tkui_code_syntax.c"
        "${TACTIK_SDL_APP_ROOT}/src/core/tkui_code_syntax_rules.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_strings.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_theme.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_message.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_file.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_dialog.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_color.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_font_dialog.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_content.c"
        # The common session is also included without text; the minimal backend uses explicit stubs.
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_data_drag.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_tooltip.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_button_image.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_button_resource.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_choice.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_toggle.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_progress.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_number.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_combo.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_list_items.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_tree_items.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_breadcrumb.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_calendar.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_picker.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_picker_model.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_tab.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_breadcrumb_input.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_tree_input.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_tree_search.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_tree_edit.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_list_edit.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_slider.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_picture.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_gif.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu_popup.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_validation.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_motion.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_layout.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_toolbar.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_toolbar_menu.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_grid.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_splitter.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_scroll.c"
        "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_rating.c")
    target_link_libraries(${target} PUBLIC ${platform})
    if(TARGET tactik_accesskit)
        target_sources(${target} PRIVATE "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_accessibility.c")
        target_link_libraries(${target} PRIVATE tactik_accesskit)
        target_compile_definitions(${target} PRIVATE TACTIK_ACCESSIBILITY=1)
    endif()
    if(TACTIK_BUILD_SDL_APP_TEXT)
        target_sources(${target} PRIVATE
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_sprite.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_sprite_file.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_code_editor.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_code_input.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_code_api.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_font.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_list_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_tree_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_breadcrumb_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_tab_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_calendar_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_calendar_panel.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_picker_view.c"
            # Independent lists of date/time working parts do not retain the owner field.
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_datetime_lists.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_datetime_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_datetime_panel.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_calendar_locale.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_tree.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_list.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_list_source.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_combo_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_combo_panel.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_combo_popup.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu_bar_view.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu_bar_draw.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu_bar.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu_bar_input.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu_draw.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_menu_panel.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_number_panel.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_number_popup.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_picker_popup.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_label.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_button.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_toggle_text.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_progress_text.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_progress_draw.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_spinner_draw.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_chart_draw.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_slider_text.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_slider_draw.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_picture_draw.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_gif_clock.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_slider_input.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_edit.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_text_transaction.c"
            "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_app_text.c")
        target_link_libraries(${target} PUBLIC tactik::text)
        if(platform STREQUAL "tactik_sdl_platform_test")
            target_link_libraries(${target} PRIVATE tactik_sdl_label_test)
            target_link_libraries(${target} PRIVATE tactik_sdl_editor_test)
        else()
            target_link_libraries(${target} PRIVATE tactik::sdl_label)
            target_link_libraries(${target} PRIVATE tactik::sdl_editor)
        endif()
        target_compile_definitions(${target} PUBLIC TACTIK_SDL_APP_TEXT=1)
        if(TARGET tactik_system_text)
            target_link_libraries(${target} PUBLIC tactik::system_text)
            target_compile_definitions(${target} PRIVATE TACTIK_SDL_APP_SYSTEM_FONTS=1)
        endif()
    else()
        target_sources(${target} PRIVATE "${TACTIK_SDL_APP_ROOT}/src/platform/tkui_sdl_code_minimal.c")
    endif()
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

tactik_add_sdl_app(tactik_sdl_app tactik_sdl_platform)
add_library(tactik::sdl_app ALIAS tactik_sdl_app)
if(BUILD_TESTING)
    tactik_add_sdl_app(tactik_sdl_app_test tactik_sdl_platform_test)
    target_compile_definitions(tactik_sdl_app_test PRIVATE TACTIK_TESTING=1)
endif()
