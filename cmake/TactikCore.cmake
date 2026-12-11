## @file TactikCore.cmake
## @brief Common C99 library without Windows SDK, SDL, and text-based system libraries.
include_guard(GLOBAL)
include(GNUInstallDirs)
get_filename_component(TACTIK_CORE_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
option(TACTIK_WARNINGS_AS_ERRORS "Treat project compiler warnings as errors" ON)

# The public header paths are the same when you add_subdirectory and after you install the package.
# configure_file keeps track of the sources and updates the copies on the next build.
set(TACTIK_CORE_GENERATED_INCLUDE "${CMAKE_CURRENT_BINARY_DIR}/generated/include")
configure_file("${CMAKE_CURRENT_LIST_DIR}/version.h.in"
    "${TACTIK_CORE_GENERATED_INCLUDE}/tactik/version.h" @ONLY)
include("${CMAKE_CURRENT_LIST_DIR}/TactikSpriteThemes.cmake")
set(tactik_core_headers
    core/tkui_date.h
    core/tkui_datetime_model.h
    core/tkui_datetime_fields.h
    core/tkui_datetime_text.h
    core/tkui_picker_visual.h
    core/tkui_calendar_layout.h
    core/tkui_calendar_model.h
    core/tkui_calendar_input.h
    core/tkui_calendar_visual.h
    core/tkui_breadcrumb_layout.h
    core/tkui_breadcrumb_visual.h
    core/tkui_toolbar_layout.h
    core/tkui_toolbar_input.h
    core/tkui_tab_layout.h
    core/tkui_tab_visual.h
    core/tkui_app_loop.h
    core/tkui_app_state.h
    core/tkui_button_visual.h
    core/tkui_button_content.h
    core/tkui_caret.h
    core/tkui_choice.h
    core/tkui_choice_visual.h
    core/tkui_toggle_visual.h
    core/tkui_progress_visual.h
    core/tkui_spinner_visual.h
    core/tkui_combo_edit.h
    core/tkui_combo_search.h
    core/tkui_list_layout.h
    core/tkui_rating_visual.h
    core/tkui_raster_star.h
    core/tkui_splitter_layout.h
    core/tkui_list_sort.h
    core/tkui_sort.h
    core/tkui_list_selection.h
    core/tkui_list_model.h
    core/tkui_list_source_state.h
    core/tkui_combo_model.h
    core/tkui_slider_model.h
    core/tkui_slider_visual.h
    core/tkui_slider_input.h
    core/tkui_gif_clock.h
    core/tkui_number_model.h
    core/tkui_number_text.h
    core/tkui_number_layout.h
    core/tkui_number_visual.h
    core/tkui_number_edit.h
    core/tkui_edit_model.h
    core/tkui_events.h
    core/tkui_data_payload.h
    core/tkui_data_drag.h
    core/tkui_field_edit.h
    core/tkui_file.h
    core/tkui_file_selection.h
    core/tkui_file_filter.h
    core/tkui_focus.h
    core/tkui_grapheme.h
    core/tkui_word.h
    core/tkui_line_break.h
    core/tkui_hit.h
    core/tkui_layout.h
    core/tkui_label_model.h
    core/tkui_lifetime.h
    core/tkui_limits.h
    core/tkui_motion.h
    core/tkui_scroll_motion.h
    core/tkui_menu_model.h
    core/tkui_menu_search.h
    core/tkui_menu_utf8.h
    core/tkui_menu_layout.h
    core/tkui_menu_visual.h
    core/tkui_press.h
    core/tkui_raster.h
    core/tkui_raster_arc.h
    core/tkui_raster_marks.h
    core/tkui_raster_image.h
    core/tkui_theme.h
    core/tkui_theme_utf8.h
    core/tkui_tree.h
    core/tkui_tree_input.h
    core/tkui_tree_model.h
    core/tkui_tree_removal.h
    core/tkui_tree_navigation.h
    core/tkui_tree_search.h
    core/tkui_tree_selection.h
    core/tkui_tree_sort.h
    core/tkui_system.h
    core/tkui_validation.h
    core/tkui_widget_state.h
    tkui_image_decode.h)
foreach(header IN LISTS tactik_core_headers)
    get_filename_component(header_name "${header}" NAME)
    configure_file("${TACTIK_CORE_ROOT}/src/${header}"
        "${TACTIK_CORE_GENERATED_INCLUDE}/tactik/core/${header_name}" COPYONLY)
endforeach()

set(tactik_core_sources
    "${TACTIK_CORE_ROOT}/src/core/tkui_date.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_calendar_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_calendar_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_datetime_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_datetime_fields.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_datetime_text.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_picker_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_calendar_input.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_calendar_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_breadcrumb_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_breadcrumb_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_toolbar_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_toolbar_input.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tab_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tab_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree_input.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree_removal.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree_navigation.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree_search.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree_projection.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree_selection.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree_sort.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_app_loop.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_button_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_button_content.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_caret.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_choice.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_choice_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_toggle_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_progress_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_spinner_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_combo_edit.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_case_fold.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_combo_search.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_list_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_rating_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_raster_star.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_splitter_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_list_sort.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_sort.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_list_selection.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_list_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_list_source_state.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_combo_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_slider_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_slider_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_slider_input.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_gif_clock.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_number_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_number_text.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_number_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_number_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_number_edit.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_raster_arc.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_code_document.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_code_document_rope.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_code_search.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_code_theme.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_edit_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_events.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_event_snapshot.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_file_selection.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_file_filter.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_data_payload.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_data_drag.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_field_edit.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_file.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_focus.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_grapheme.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_line_break.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_hit.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_label_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_lifetime.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_motion.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_scroll_motion.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_menu_model.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_menu_search.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_menu_utf8.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_menu_layout.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_menu_visual.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_press.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_raster.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_raster_marks.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_raster_image.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_theme.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_sprite_theme.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_theme_utf8.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_tree.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_system.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_validation.c"
    "${TACTIK_CORE_ROOT}/src/core/tkui_widget_state.c"
    "${TACTIK_CORE_ROOT}/src/tkui_unicode.c"
    "${TACTIK_CORE_ROOT}/src/tkui_image_decode.c"
    "${TACTIK_CORE_ROOT}/src/tkui_memory.c")

## @brief Creates a common kernel version with the same strict C99 flags.
## @param target Name of the new static library.
## @return returns nothing; creates a target without any dependencies on the graphical platform.
function(tactik_add_core_library target)
    add_library(${target} STATIC ${tactik_core_sources})
    target_include_directories(${target} PRIVATE "${tactik_sprite_generated}")
    target_include_directories(${target} PUBLIC
        "$<BUILD_INTERFACE:${TACTIK_CORE_ROOT}/include>"
        "$<BUILD_INTERFACE:${TACTIK_CORE_GENERATED_INCLUDE}>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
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

tactik_add_core_library(tactik_core)
add_library(tactik::core ALIAS tactik_core)
set_target_properties(tactik_core PROPERTIES EXPORT_NAME core)

if(BUILD_TESTING)
    # The failure simulator and counters belong to a separate copy of the allocator, as with native tests.
    tactik_add_core_library(tactik_core_test)
    target_include_directories(tactik_core_test PRIVATE "${TACTIK_CORE_ROOT}/tests")
    target_compile_definitions(tactik_core_test PRIVATE TACTIK_TESTING=1)
endif()
