## @file TactikSDLExamples.cmake
## @brief Build the C99 and C++14 SDL examples and register their unattended tests.
if(NOT TARGET tactik::sdl_editor)
    message(FATAL_ERROR "SDL examples require TACTIK_BUILD_SDL_PLATFORM and TACTIK_BUILD_TEXT")
endif()

## @brief Register an executable when the full suite or this specific example is requested.
## @param target Build target and output name.
## @param source Application entry point relative to the checkout or SDK documentation root.
## @param ARGN Additional shared sources relative to the same root.
## @return No return value. Unselected sources are never added to the build graph.
function(tactik_example_executable target source)
    if(NOT TACTIK_EXAMPLE_TARGET OR TACTIK_EXAMPLE_TARGET STREQUAL target)
        if(TACTIK_EXAMPLE_DIRECTORY)
            get_filename_component(filename "${source}" NAME)
            set(source "${TACTIK_EXAMPLE_DIRECTORY}/${filename}")
        else()
            set(source "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../${source}")
        endif()
        set(shared_sources ${ARGN})
        list(TRANSFORM shared_sources PREPEND "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../")
        add_executable(${target} "${source}" ${shared_sources})
    endif()
endfunction()

## @brief Enable the native test driver for an example in a testing build.
## @param target Existing example executable.
## @return No return value. The driver is available only in the source checkout.
function(tactik_example_smoke target)
    target_compile_definitions(${target} PRIVATE TACTIK_EXAMPLE_SMOKE=1)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../tests/examples")
    target_link_libraries(${target} PRIVATE SDL3::SDL3)
endfunction()

if(NOT TACTIK_EXAMPLES_FROM_SDK)
    tactik_example_executable(sdl_editor_c examples/sdl_editor_c/sdl_editor_c.c)
    tactik_example_executable(sdl_editor_cpp examples/sdl_editor_cpp/sdl_editor_cpp.cpp)
endif()
if(BUILD_TESTING)
    # Fixed file eliminates system re-picking of thousands of full scene fonts.
    if(WIN32)
        set(main_demo_font "$ENV{WINDIR}/Fonts/segoeui.ttf")
    else()
        set(main_demo_font "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")
    endif()
    configure_file("${CMAKE_CURRENT_LIST_DIR}/../tests/fonts/color-fixture.ttf"
        "${CMAKE_CURRENT_BINARY_DIR}/color-fixture.ttf" COPYONLY)
    configure_file("${CMAKE_CURRENT_LIST_DIR}/../tests/fonts/bitmap-fixture.bdf"
        "${CMAKE_CURRENT_BINARY_DIR}/bitmap-fixture.bdf" COPYONLY)
endif()
foreach(target IN ITEMS sdl_editor_c sdl_editor_cpp)
    if(NOT TARGET ${target})
        continue()
    endif()
    target_link_libraries(${target} PRIVATE tactik::sdl_editor tactik::sdl_label)
    if(TARGET tactik_font_locator)
        target_link_libraries(${target} PRIVATE tactik::system_text)
        target_compile_definitions(${target} PRIVATE TACTIK_SDL_SYSTEM_FONTS=1)
    endif()
    tactik_compile_options(${target})
    if(WIN32)
        # The normal CRT main; the minimum version of the PE header does not replace the Windows 7 runtime.
        if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_link_options(${target} PRIVATE /SUBSYSTEM:CONSOLE,6.01 /MANIFEST:EMBED)
        else()
            target_link_options(${target} PRIVATE
                "LINKER:SHELL:/SUBSYSTEM:CONSOLE,6.01" "LINKER:/MANIFEST:EMBED")
        endif()
    endif()
    if(BUILD_TESTING)
        tactik_example_smoke(${target})
        add_test(NAME ${target}_smoke COMMAND ${target} --smoke)
        set_tests_properties(${target}_smoke PROPERTIES LABELS gui TIMEOUT 15)
        add_test(NAME ${target}_high_contrast COMMAND ${target} --smoke-high-contrast)
        set_tests_properties(${target}_high_contrast PROPERTIES LABELS gui TIMEOUT 15)
        add_test(NAME ${target}_color COMMAND ${target} --smoke)
        add_test(NAME ${target}_color_high_contrast COMMAND ${target} --smoke-high-contrast)
        set_tests_properties(${target}_color ${target}_color_high_contrast PROPERTIES
            LABELS gui TIMEOUT 15 ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME ${target}_bitmap COMMAND ${target} --smoke)
        add_test(NAME ${target}_bitmap_high_contrast COMMAND ${target} --smoke-high-contrast)
        set_tests_properties(${target}_bitmap ${target}_bitmap_high_contrast PROPERTIES
            LABELS gui TIMEOUT 15 ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
    endif()
endforeach()

if(TACTIK_BUILD_SDL_APP_TEXT)
    include("${CMAKE_CURRENT_LIST_DIR}/TactikGUIExecutable.cmake")
    tactik_example_executable(theme_designer examples/theme_designer/theme_designer.c)
    if(TARGET theme_designer)
        target_link_libraries(theme_designer PRIVATE tactik::ui)
        tactik_compile_options(theme_designer)
        tactik_gui_executable(theme_designer)
    endif()
    tactik_example_executable(componentsdemo examples/componentsdemo/componentsdemo.c)
    if(TARGET componentsdemo)
        target_link_libraries(componentsdemo PRIVATE tactik::ui)
        tactik_compile_options(componentsdemo)
        tactik_gui_executable(componentsdemo)
        if(BUILD_TESTING)
            tactik_example_smoke(componentsdemo)
            add_test(NAME componentsdemo_light COMMAND componentsdemo --smoke)
            add_test(NAME componentsdemo_dark COMMAND componentsdemo --smoke-dark)
            add_test(NAME componentsdemo_compact COMMAND componentsdemo --smoke-compact)
            add_test(NAME componentsdemo_dark_compact COMMAND componentsdemo --smoke-dark-compact)
            set_tests_properties(componentsdemo_light componentsdemo_dark
                componentsdemo_compact componentsdemo_dark_compact PROPERTIES LABELS gui TIMEOUT 30
                ENVIRONMENT "TACTIK_SDL_FONT=${main_demo_font}")
        endif()
    endif()
    # Build each focused scene with the same window and event loop.
    set(component_examples
        window column_layout row_layout label button checkbox edit_line slider progress_bar
        spacer radio_button combo_box picture_box gif_animation badge list_view tree_view
        progress_spinner calendar repeat_button hyperlink_button drop_down_button split_button
        toggle_split_button toggle_button list_box rating_control toggle_switch number_box
        tab_view tab_view_item menu_flyout menu_bar breadcrumb_bar calendar_date_picker
        date_picker time_picker scroll_view grid_layout form_layout splitter tool_bar code_editor
        chart)
    foreach(component IN LISTS component_examples)
        set(target "example_${component}")
        tactik_example_executable(${target}
            "examples/${component}/example.c" examples/shared/component_app.c)
        if(NOT TARGET ${target})
            continue()
        endif()
        if(component STREQUAL "picture_box" OR component STREQUAL "gif_animation")
            include("${CMAKE_CURRENT_LIST_DIR}/TactikDemoAssets.cmake")
            target_link_libraries(${target} PRIVATE tactik_demo_assets)
        endif()
        target_link_libraries(${target} PRIVATE tactik::ui)
        tactik_compile_options(${target})
        tactik_gui_executable(${target})
        if(BUILD_TESTING)
            add_test(NAME ${target}_construction COMMAND ${target} --smoke)
            set_tests_properties(${target}_construction PROPERTIES LABELS gui TIMEOUT 30)
        endif()
    endforeach()

    if(NOT TACTIK_EXAMPLES_FROM_SDK)
        tactik_example_executable(demo_c examples/gallery_c/demo.c)
    endif()
    tactik_example_executable(demo_cpp examples/gallery_cpp/demo_cpp.cpp)
    foreach(language IN ITEMS c cpp)
        set(target "demo_${language}")
        if(NOT TARGET ${target})
            continue()
        endif()
        include("${CMAKE_CURRENT_LIST_DIR}/TactikDemoAssets.cmake")
        if(language STREQUAL "c")
            include("${CMAKE_CURRENT_LIST_DIR}/TactikDemoSettings.cmake")
            target_link_libraries(demo_c PRIVATE tactik::ui tactik_demo_settings)
        else()
            target_link_libraries(demo_cpp PRIVATE tactik::ui_cpp)
        endif()
        # A compatible build name does not create a second instance of the program or C ABI.
        add_custom_target(sdl_main_demo_${language} DEPENDS ${target})
        target_link_libraries(${target} PRIVATE tactik_demo_assets)
        target_compile_definitions(${target} PRIVATE
            TACTIK_DEMO_PORTABLE_ASSETS=1 TACTIK_DEMO_SDL=1)
        tactik_compile_options(${target})
        tactik_gui_executable(${target})
        if(BUILD_TESTING)
            set(test_name "sdl_main_demo_${language}_smoke")
            tactik_example_smoke(${target})
            add_test(NAME ${test_name} COMMAND ${target})
            set(code_test "sdl_main_demo_${language}_code")
            add_test(NAME ${code_test} COMMAND ${target})
            set(custom_code_test "sdl_main_demo_${language}_code_custom")
            add_test(NAME ${custom_code_test} COMMAND ${target})
            set(classic_test "sdl_main_demo_${language}_sprites_classic")
            add_test(NAME ${classic_test} COMMAND ${target})
            if(language STREQUAL "c")
                set(classic_mode sprites_classic)
            else()
                set(classic_mode sprites_classic_dark)
            endif()
            # The full scene and model checks take about 50 seconds on x86; leave a bit for CI.
            set_tests_properties(${test_name} PROPERTIES LABELS gui TIMEOUT 120 RUN_SERIAL TRUE
                ENVIRONMENT
                    "TACTIK_DEMO_DISABLE_SETTINGS=1;TACTIK_DEMO_SMOKE=1;TACTIK_SDL_FONT=${main_demo_font}")
            # We are waiting for the real color of directive glyphs on the surface of both demos.
            set_tests_properties(${code_test} PROPERTIES LABELS gui TIMEOUT 120 RUN_SERIAL TRUE
                ENVIRONMENT
                    "TACTIK_DEMO_DISABLE_SETTINGS=1;TACTIK_DEMO_SMOKE=code;TACTIK_SDL_FONT=${main_demo_font}")
            # Custom rules go through the ComboBox event and render both demos.
            set_tests_properties(${custom_code_test} PROPERTIES LABELS gui TIMEOUT 120 RUN_SERIAL TRUE
                ENVIRONMENT
                    "TACTIK_DEMO_DISABLE_SETTINGS=1;TACTIK_DEMO_SMOKE=code_custom;TACTIK_SDL_FONT=${main_demo_font}")
            set_tests_properties(${classic_test} PROPERTIES LABELS gui TIMEOUT 120 RUN_SERIAL TRUE
                ENVIRONMENT
                    "TACTIK_DEMO_DISABLE_SETTINGS=1;TACTIK_DEMO_SMOKE=${classic_mode};TACTIK_SDL_FONT=${main_demo_font}")
        endif()
    endforeach()

    # Short examples use the public API and do not require Win32 components.
    tactik_example_executable(demo_utf8 examples/utf8_c/demo_utf8.c)
    tactik_example_executable(demo_cpp_utf8 examples/utf8_cpp/demo_utf8.cpp)
    tactik_example_executable(objects_cpp examples/objects_cpp/objects_cpp.cpp)
    tactik_example_executable(code_view examples/code_view/code_view.c)
    foreach(target IN ITEMS demo_utf8 demo_cpp_utf8 objects_cpp code_view)
        if(NOT TARGET ${target})
            continue()
        endif()
        target_link_libraries(${target} PRIVATE tactik::sdl_app)
        tactik_compile_options(${target})
        tactik_gui_executable(${target})
        if(BUILD_TESTING)
            if(target STREQUAL "code_view")
                tactik_example_smoke(${target})
            else()
                target_compile_definitions(${target} PRIVATE TACTIK_EXAMPLE_SMOKE=1)
            endif()
            if(WIN32)
                # The default getenv only reads the test flag; the buffer is not changed.
                target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
            endif()
            add_test(NAME ${target}_construction COMMAND ${target})
            set_tests_properties(${target}_construction PROPERTIES LABELS gui TIMEOUT 30
                ENVIRONMENT "TACTIK_DEMO_SMOKE=1;TACTIK_SDL_FONT=${main_demo_font}")
        endif()
    endforeach()
    if(BUILD_TESTING AND TARGET code_view)
        # The full editor script renders after each input and can exceed 30 seconds in Debug.
        foreach(pad_mode IN ITEMS light dark)
            add_test(NAME code_pad_${pad_mode} COMMAND code_view)
            set_tests_properties(code_pad_${pad_mode} PROPERTIES LABELS gui TIMEOUT 120
                ENVIRONMENT "TACTIK_DEMO_SMOKE=pad;TACTIK_SDL_FONT=${main_demo_font}")
        endforeach()
        set_property(TEST code_pad_dark APPEND PROPERTY ENVIRONMENT "TACTIK_CODE_VIEW_DARK=1")
        # Both variants of the showcase check the commands of the panel and the actual frame presented.
        add_test(NAME code_view_dark COMMAND code_view)
        set_tests_properties(code_view_dark PROPERTIES LABELS gui TIMEOUT 30
            ENVIRONMENT
                "TACTIK_DEMO_SMOKE=1;TACTIK_CODE_VIEW_DARK=1;TACTIK_SDL_FONT=${main_demo_font}")
    endif()
    # Public examples do not create their own tree, renderer, or window loop.
    tactik_example_executable(sdl_public_c examples/sdl_app_c/sdl_app_c.c)
    tactik_example_executable(sdl_public_cpp examples/sdl_app_cpp/sdl_app_cpp.cpp)
    tactik_example_executable(sprite_theme_c examples/sprite_theme_c/sprite_theme_c.c)
    tactik_example_executable(sprite_theme_cpp examples/sprite_theme_cpp/sprite_theme_cpp.cpp)
    foreach(target IN ITEMS sdl_public_c sdl_public_cpp sprite_theme_c sprite_theme_cpp)
        if(NOT TARGET ${target})
            continue()
        endif()
        target_link_libraries(${target} PRIVATE tactik::sdl_app)
        tactik_compile_options(${target})
        if(WIN32)
            # Keep the console CRT entry point for command-line arguments and diagnostics.
            if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
                target_link_options(${target} PRIVATE /SUBSYSTEM:CONSOLE,6.01 /MANIFEST:EMBED)
            else()
                target_link_options(${target} PRIVATE
                    "LINKER:SHELL:/SUBSYSTEM:CONSOLE,6.01" "LINKER:/MANIFEST:EMBED")
            endif()
        endif()
        if(BUILD_TESTING AND target MATCHES "^sdl_public_")
            # Worker and surface check are only available for test assembly examples.
            tactik_example_smoke(${target})
            add_test(NAME ${target}_smoke COMMAND ${target} --smoke)
            add_test(NAME ${target}_dark COMMAND ${target} --smoke-dark)
            add_test(NAME ${target}_compact COMMAND ${target} --smoke-compact)
            add_test(NAME ${target}_compact_dark COMMAND ${target} --smoke-dark-compact)
            set_tests_properties(${target}_compact ${target}_compact_dark
                PROPERTIES LABELS gui TIMEOUT 30)
            set_tests_properties(${target}_smoke ${target}_dark PROPERTIES LABELS gui TIMEOUT 15)
            foreach(font IN ITEMS color bitmap)
                add_test(NAME ${target}_${font} COMMAND ${target} --smoke)
                add_test(NAME ${target}_${font}_dark COMMAND ${target} --smoke-dark)
                if(font STREQUAL "color")
                    set(font_file color-fixture.ttf)
                else()
                    set(font_file bitmap-fixture.bdf)
                endif()
                set_tests_properties(${target}_${font} ${target}_${font}_dark PROPERTIES
                    LABELS gui TIMEOUT 15 ENVIRONMENT "TACTIK_SDL_FONT=${font_file}")
            endforeach()
        endif()
    endforeach()
endif()

if(TACTIK_EXAMPLE_TARGET AND NOT TARGET "${TACTIK_EXAMPLE_TARGET}")
    message(FATAL_ERROR "Unknown example target: ${TACTIK_EXAMPLE_TARGET}")
endif()
