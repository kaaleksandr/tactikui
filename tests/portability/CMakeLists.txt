## @file CMakeLists.txt
## @brief Common kernel checks and explicitly enabled SDL/text services.
cmake_minimum_required(VERSION 3.20)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/TactikVersion.cmake")
tactik_get_project_version(tactik_version)
project(TactikPortability VERSION "${tactik_version}" LANGUAGES C)
include(CTest)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
# The standalone Windows build uses the same CRT as the root and the static text prefix.
if(WIN32 AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

get_filename_component(TACTIK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
include("${TACTIK_ROOT}/cmake/TactikCore.cmake")
if(NOT BUILD_TESTING)
    return()
endif()

## @brief Creates an independent C99 test with the same strict warnings.
## @param target The target name; the source file is called target.c in the current directory.
## @param test_name The name of the CTest.
## @param library Common kernel version: normal or memory failure simulated.
## @param ARGN Optional arguments to run the test, such as the path to the data.
## @return does not return anything; it records the target and the check.
function(tactik_portable_test target test_name library)
    add_executable(${target} "${target}.c")
    target_link_libraries(${target} PRIVATE ${library})
    if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME ${test_name} COMMAND ${target} ${ARGN})
endfunction()

if(TACTIK_BUILD_SDL_APP_TEXT)
    if(WIN32 AND TACTIK_SDL_CLIPBOARD_SOURCE)
        # We are checking the dependency code, not the second implementation of the algorithm.
        file(READ "${TACTIK_SDL_CLIPBOARD_SOURCE}" clipboard_source)
        string(FIND "${clipboard_source}" "static BOOL WIN_OpenClipboard(" clipboard_start)
        string(FIND "${clipboard_source}" "static void WIN_CloseClipboard(" clipboard_end)
        if(clipboard_start LESS 0 OR clipboard_end LESS clipboard_start)
            message(FATAL_ERROR "Cannot extract the patched SDL clipboard function")
        endif()
        math(EXPR clipboard_length "${clipboard_end} - ${clipboard_start}")
        string(SUBSTRING "${clipboard_source}" ${clipboard_start} ${clipboard_length}
            SDL_OPEN_CLIPBOARD)
        string(STRIP "${SDL_OPEN_CLIPBOARD}" SDL_OPEN_CLIPBOARD)
        configure_file(test_sdl_clipboard_window.c.in test_sdl_clipboard_window.c @ONLY)
        add_executable(test_sdl_clipboard_window
            "${CMAKE_CURRENT_BINARY_DIR}/test_sdl_clipboard_window.c")
        if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_compile_options(test_sdl_clipboard_window PRIVATE /W4 /WX /utf-8)
        else()
            target_compile_options(test_sdl_clipboard_window PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endif()
        add_test(NAME sdl_clipboard_window COMMAND test_sdl_clipboard_window)
    endif()
    # Unlike the test backend, the regular library is required to export the entire C ABI.
    enable_language(CXX)
    # Public C++ scripts are preserved when removing HWND regression targets.
    foreach(component IN ITEMS
        validation combo grid datetime toolbar list_source list_edit edit_commands label
        splitter menu list_columns)
        set(target "test_cpp_${component}")
        add_executable(${target} "test_cpp_${component}.cpp")
        target_link_libraries(${target} PRIVATE tactik::sdl_app)
        set_target_properties(${target} PROPERTIES
            CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
        if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
        else()
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endif()
        add_test(NAME "cpp_${component}" COMMAND ${target})
        if(WIN32)
            set(cpp_fixture_font "$ENV{WINDIR}/Fonts/segoeui.ttf")
        else()
            set(cpp_fixture_font "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")
        endif()
        set_tests_properties("cpp_${component}" PROPERTIES LABELS gui TIMEOUT 30
            ENVIRONMENT "TACTIK_SDL_FONT=${cpp_fixture_font}")
    endforeach()
    # One script checks free functions, const/lvalue functors and noexcept lambdas.
    foreach(standard IN ITEMS 14 17)
        set(target "test_cpp_callbacks_${standard}")
        add_executable(${target} test_cpp_callbacks.cpp)
        target_link_libraries(${target} PRIVATE tactik::sdl_app)
        set_target_properties(${target} PROPERTIES
            CXX_STANDARD ${standard} CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
        if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
        else()
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endif()
        add_test(NAME "cpp_callbacks_${standard}" COMMAND ${target})
        set_tests_properties("cpp_callbacks_${standard}" PROPERTIES LABELS gui TIMEOUT 30
            ENVIRONMENT "TACTIK_SDL_FONT=${cpp_fixture_font}")
    endforeach()
    # UTF-8 RAII and cancel are checked with a common callback guard and allocation accounting.
    add_executable(test_cpp_utf8 test_cpp_utf8.cpp)
    target_link_libraries(test_cpp_utf8 PRIVATE tactik_sdl_app_test)
    set_target_properties(test_cpp_utf8 PROPERTIES
        CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(test_cpp_utf8 PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(test_cpp_utf8 PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME cpp_utf8 COMMAND test_cpp_utf8)
    set_tests_properties(cpp_utf8 PROPERTIES LABELS gui TIMEOUT 30
        ENVIRONMENT "TACTIK_SDL_FONT=${cpp_fixture_font}")

    # A C++ callback destructor reentry should not lose a new window of the same owner.
    add_executable(test_cpp_window_lifetime test_cpp_window_lifetime.cpp)
    target_link_libraries(test_cpp_window_lifetime PRIVATE tactik_sdl_app_test)
    set_target_properties(test_cpp_window_lifetime PROPERTIES
        CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(test_cpp_window_lifetime PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(test_cpp_window_lifetime PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME cpp_window_lifetime COMMAND test_cpp_window_lifetime)
    set_tests_properties(cpp_window_lifetime PROPERTIES LABELS gui TIMEOUT 30
        ENVIRONMENT "TACTIK_SDL_FONT=${cpp_fixture_font}")

    # Static contracts do not create windows and are available without display.
    foreach(standard IN ITEMS 14 17)
        set(target "test_cpp_component_surface_${standard}")
        add_executable(${target} test_cpp_component_surface.cpp)
        target_link_libraries(${target} PRIVATE tactik::sdl_app)
        set_target_properties(${target} PROPERTIES
            CXX_STANDARD ${standard} CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
        add_test(NAME "cpp_component_surface_${standard}" COMMAND ${target})
        set_tests_properties("cpp_component_surface_${standard}" PROPERTIES LABELS abi)
    endforeach()
    set(tactik_api_link_output "${CMAKE_CURRENT_BINARY_DIR}/api-link")
    add_custom_command(
        OUTPUT "${tactik_api_link_output}/api-link.c" "${tactik_api_link_output}/api-link.cpp"
        COMMAND "${CMAKE_COMMAND}"
            "-DTACTIK_API_INCLUDE=${TACTIK_ROOT}/include/tactik"
            "-DTACTIK_API_OUTPUT=${tactik_api_link_output}"
            -P "${TACTIK_ROOT}/cmake/GenerateAPILinkCheck.cmake"
        DEPENDS "${TACTIK_ROOT}/cmake/GenerateAPILinkCheck.cmake"
            "${TACTIK_ROOT}/include/tactik/tui.h"
            "${TACTIK_ROOT}/include/tactik/tkui_utf8.h"
            "${TACTIK_ROOT}/include/tactik/tkui_code_editor.h"
            "${TACTIK_ROOT}/include/tactik/tkui_code_document.h"
            "${TACTIK_ROOT}/include/tactik/tkui_code_syntax.h"
            "${TACTIK_ROOT}/include/tactik/tkui_code_view.h"
            "${TACTIK_ROOT}/include/tactik/tkui_system.h"
        VERBATIM)
    foreach(language IN ITEMS c cpp)
        set(target "test_sdl_api_link_${language}")
        add_executable(${target} "${tactik_api_link_output}/api-link.${language}")
        target_link_libraries(${target} PRIVATE tactik::sdl_app)
        set_target_properties(${target} PROPERTIES
            C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
            CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
        if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_compile_options(${target} PRIVATE /W4 /WX /utf-8)
        else()
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endif()
        add_test(NAME "sdl_api_link_${language}" COMMAND ${target})
        set_tests_properties("sdl_api_link_${language}" PROPERTIES LABELS abi)
    endforeach()
    # The font preparation does not require a display; fixtures do not depend on TACTIK_TEST_TEXT.
    foreach(fixture IN ITEMS collection-fixture.ttc color-fixture.ttf bitmap-fixture.bdf)
        configure_file("${TACTIK_ROOT}/tests/fonts/${fixture}"
            "${CMAKE_CURRENT_BINARY_DIR}/${fixture}" COPYONLY)
    endforeach()
    # The Image API gets copies of its own fixture, including the actual Unicode path of the CRT.
    configure_file("${TACTIK_ROOT}/tests/images/quadrants.png"
        "${CMAKE_CURRENT_BINARY_DIR}/button-image.png" COPYONLY)
    configure_file("${TACTIK_ROOT}/tests/images/quadrants.png"
        "${CMAKE_CURRENT_BINARY_DIR}/button-image-Ж-🚀.png" COPYONLY)
    configure_file("${TACTIK_ROOT}/tests/images/alpha.png"
        "${CMAKE_CURRENT_BINARY_DIR}/button-alpha.png" COPYONLY)
    configure_file("${TACTIK_ROOT}/tests/images/animated.gif"
        "${CMAKE_CURRENT_BINARY_DIR}/button-animated.gif" COPYONLY)
    tactik_portable_test(test_sdl_app_font sdl_app_font tactik_sdl_app)
    tactik_portable_test(test_sdl_list_view sdl_list_view tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_list_view PRIVATE TACTIK_TESTING=1)
    add_test(NAME sdl_list_view_color COMMAND test_sdl_list_view color-fixture.ttf)
    add_test(NAME sdl_list_view_bitmap COMMAND test_sdl_list_view bitmap-fixture.bdf)
    # TreeView uses the same caption/raster and checks its own string geometry.
    tactik_portable_test(test_sdl_tree_view sdl_tree_view tactik_sdl_app_test collection-fixture.ttc)
    target_compile_definitions(test_sdl_tree_view PRIVATE TACTIK_TESTING=1)
    tactik_portable_test(test_sdl_breadcrumb_view sdl_breadcrumb_view tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_breadcrumb_view PRIVATE TACTIK_TESTING=1)
    tactik_portable_test(test_sdl_tab_view sdl_tab_view tactik_sdl_app_test collection-fixture.ttc)
    target_compile_definitions(test_sdl_tab_view PRIVATE TACTIK_TESTING=1)
    tactik_portable_test(test_sdl_calendar_view sdl_calendar_view tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_calendar_view PRIVATE TACTIK_TESTING=1)
    # The actual popup uses the same Calendar renderer; here the ownership and staging are checked.
    tactik_portable_test(test_sdl_calendar_panel sdl_calendar_panel tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_calendar_panel PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_calendar_panel PROPERTIES LABELS gui TIMEOUT 180)
    tactik_portable_test(test_calendar_locale calendar_locale tactik_sdl_app_test)
    target_compile_definitions(test_calendar_locale PRIVATE TACTIK_TESTING=1)
    # The lists are checked without display: locale, allowed values and memory failures.
    tactik_portable_test(test_sdl_datetime_lists sdl_datetime_lists tactik_sdl_app_test)
    target_compile_definitions(test_sdl_datetime_lists PRIVATE TACTIK_TESTING=1)
    # The composer panel reuses the tested picker/caption rendering paths.
    tactik_portable_test(test_sdl_datetime_view sdl_datetime_view tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_datetime_view PRIVATE TACTIK_TESTING=1)
    add_test(NAME sdl_datetime_view_color COMMAND test_sdl_datetime_view color-fixture.ttf)
    add_test(NAME sdl_datetime_view_bitmap COMMAND test_sdl_datetime_view bitmap-fixture.bdf)
    # Popup has working lists and separately checks pop-ups and resize failures.
    tactik_portable_test(test_sdl_datetime_panel sdl_datetime_panel tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_datetime_panel PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_datetime_panel PROPERTIES LABELS gui TIMEOUT 180)
    tactik_portable_test(test_sdl_picker_view sdl_picker_view tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_picker_view PRIVATE TACTIK_TESTING=1)
    add_test(NAME sdl_picker_view_color COMMAND test_sdl_picker_view color-fixture.ttf)
    add_test(NAME sdl_picker_view_bitmap COMMAND test_sdl_picker_view bitmap-fixture.bdf)
    add_test(NAME sdl_calendar_view_color COMMAND test_sdl_calendar_view color-fixture.ttf)
    add_test(NAME sdl_calendar_view_bitmap COMMAND test_sdl_calendar_view bitmap-fixture.bdf)
    add_test(NAME sdl_tab_view_color COMMAND test_sdl_tab_view color-fixture.ttf)
    add_test(NAME sdl_tab_view_bitmap COMMAND test_sdl_tab_view bitmap-fixture.bdf)
    add_test(NAME sdl_breadcrumb_view_color COMMAND test_sdl_breadcrumb_view color-fixture.ttf)
    add_test(NAME sdl_breadcrumb_view_bitmap COMMAND test_sdl_breadcrumb_view bitmap-fixture.bdf)
    add_test(NAME sdl_tree_view_color COMMAND test_sdl_tree_view color-fixture.ttf)
    add_test(NAME sdl_tree_view_bitmap COMMAND test_sdl_tree_view bitmap-fixture.bdf)
    tactik_portable_test(test_sdl_combo_view sdl_combo_view tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_combo_view PRIVATE TACTIK_TESTING=1)
    add_test(NAME sdl_combo_view_color COMMAND test_sdl_combo_view color-fixture.ttf)
    add_test(NAME sdl_combo_view_bitmap COMMAND test_sdl_combo_view bitmap-fixture.bdf)
    tactik_portable_test(test_sdl_app_menu_view sdl_app_menu_view tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_app_menu_view PRIVATE TACTIK_TESTING=1)
    tactik_portable_test(test_sdl_app_menu_bar_view sdl_app_menu_bar_view tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_app_menu_bar_view PRIVATE TACTIK_TESTING=1)
    add_test(NAME sdl_app_menu_bar_view_color COMMAND test_sdl_app_menu_bar_view color-fixture.ttf)
    add_test(NAME sdl_app_menu_bar_view_bitmap COMMAND test_sdl_app_menu_bar_view bitmap-fixture.bdf)
    add_test(NAME sdl_app_menu_view_color COMMAND test_sdl_app_menu_view color-fixture.ttf)
    add_test(NAME sdl_app_menu_view_bitmap COMMAND test_sdl_app_menu_view bitmap-fixture.bdf)
    tactik_portable_test(test_sdl_app_menu_panel sdl_app_menu_panel tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_app_menu_panel PRIVATE TACTIK_TESTING=1)
    tactik_portable_test(test_sdl_combo_panel sdl_combo_panel tactik_sdl_app_test
        collection-fixture.ttc)
    target_compile_definitions(test_sdl_combo_panel PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_combo_panel PROPERTIES LABELS gui TIMEOUT 120)
    tactik_portable_test(test_sdl_number_panel sdl_number_panel tactik_sdl_app_test)
    target_compile_definitions(test_sdl_number_panel PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_number_panel PROPERTIES LABELS gui TIMEOUT 60)
    tactik_portable_test(test_sdl_app_combo_edit sdl_app_combo_edit tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_combo_edit PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_combo_edit PROPERTIES LABELS gui TIMEOUT 60
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    tactik_portable_test(test_sdl_app_combo_search sdl_app_combo_search tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_combo_search PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_combo_search PROPERTIES LABELS gui TIMEOUT 60
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    tactik_portable_test(test_sdl_app_combo_popup sdl_app_combo_popup tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_combo_popup PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_combo_popup PROPERTIES LABELS gui TIMEOUT 60
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    tactik_portable_test(test_sdl_app_number_popup sdl_app_number_popup tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_number_popup PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_number_popup PROPERTIES LABELS gui TIMEOUT 60
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    add_test(NAME sdl_app_menu_panel_color COMMAND test_sdl_app_menu_panel color-fixture.ttf)
    add_test(NAME sdl_app_menu_panel_bitmap COMMAND test_sdl_app_menu_panel bitmap-fixture.bdf)
    set_tests_properties(sdl_app_menu_panel sdl_app_menu_panel_color sdl_app_menu_panel_bitmap
        PROPERTIES LABELS gui TIMEOUT 60)
    tactik_portable_test(test_sdl_app_menu_popup sdl_app_menu_popup tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_menu_popup PRIVATE TACTIK_TESTING=1)
    add_test(NAME sdl_app_menu_popup_color COMMAND test_sdl_app_menu_popup)
    add_test(NAME sdl_app_menu_popup_bitmap COMMAND test_sdl_app_menu_popup)
    set_tests_properties(sdl_app_menu_popup PROPERTIES LABELS gui TIMEOUT 60
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    set_tests_properties(sdl_app_menu_popup_color PROPERTIES LABELS gui TIMEOUT 60
        ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
    set_tests_properties(sdl_app_menu_popup_bitmap PROPERTIES LABELS gui TIMEOUT 60
        ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
    tactik_portable_test(test_sdl_app_layout_text sdl_app_layout_text tactik_sdl_app)
    tactik_portable_test(test_sdl_app_toolbar_layout sdl_app_toolbar_layout tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_toolbar_layout PRIVATE TACTIK_TESTING=1)
    tactik_portable_test(test_sdl_app_toolbar sdl_app_toolbar tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_toolbar PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_toolbar PROPERTIES LABELS gui TIMEOUT 120
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    tactik_portable_test(test_sdl_app_toolbar_menu sdl_app_toolbar_menu tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_toolbar_menu PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_toolbar_menu PROPERTIES LABELS gui TIMEOUT 180
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    # Full editor integration checks background analysis and public events.
    tactik_portable_test(test_code_syntax code_syntax tactik_sdl_app_test)
    tactik_portable_test(test_sdl_code_editor sdl_code_editor tactik_sdl_app_test)
    tactik_portable_test(test_sdl_code_input sdl_code_input tactik_sdl_app_test)
    target_compile_definitions(test_sdl_code_input PRIVATE TACTIK_TESTING=1)
    target_compile_definitions(test_sdl_code_editor PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_code_input sdl_code_editor PROPERTIES LABELS gui TIMEOUT 120
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    if(TARGET tactik_system_text)
        # Checks the actual family selection, even if the parent process has specified a font file.
        add_test(NAME sdl_code_editor_font COMMAND "${CMAKE_COMMAND}" -E env
            --unset=TACTIK_SDL_FONT "$<TARGET_FILE:test_sdl_code_editor>" --font-columns)
        set_tests_properties(sdl_code_editor_font PROPERTIES LABELS gui TIMEOUT 120)
    endif()
    tactik_portable_test(test_sdl_app_badge sdl_app_badge tactik_sdl_app_test)
    tactik_portable_test(test_sdl_app_splitter sdl_app_splitter tactik_sdl_app_test)
    tactik_portable_test(test_sdl_app_rating sdl_app_rating tactik_sdl_app_test)
    tactik_portable_test(test_sdl_app_tooltip sdl_app_tooltip tactik_sdl_app_test)
    tactik_portable_test(test_sdl_app_scroll sdl_app_scroll tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_scroll PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_scroll PROPERTIES TIMEOUT 180 LABELS gui
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    add_test(NAME sdl_app_scroll_color COMMAND test_sdl_app_scroll)
    add_test(NAME sdl_app_scroll_bitmap COMMAND test_sdl_app_scroll)
    set_tests_properties(sdl_app_scroll_color PROPERTIES TIMEOUT 180 LABELS gui
        ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
    set_tests_properties(sdl_app_scroll_bitmap PROPERTIES TIMEOUT 180 LABELS gui
        ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
    target_compile_definitions(test_sdl_app_tooltip PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_tooltip PROPERTIES LABELS gui TIMEOUT 180
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    add_test(NAME sdl_app_tooltip_color COMMAND test_sdl_app_tooltip)
    add_test(NAME sdl_app_tooltip_bitmap COMMAND test_sdl_app_tooltip)
    set_tests_properties(sdl_app_tooltip_color PROPERTIES LABELS gui TIMEOUT 180
        ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
    set_tests_properties(sdl_app_tooltip_bitmap PROPERTIES LABELS gui TIMEOUT 180
        ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
    target_compile_definitions(test_sdl_app_rating PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_rating PROPERTIES LABELS gui TIMEOUT 180
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    target_compile_definitions(test_sdl_app_splitter PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_splitter PROPERTIES LABELS gui TIMEOUT 180
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    target_compile_definitions(test_sdl_app_badge PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_badge PROPERTIES LABELS gui TIMEOUT 180
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    tactik_portable_test(test_sdl_app_label_resources sdl_app_label_resources tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_label_resources PRIVATE TACTIK_TESTING=1)
    if(TACTIK_TEST_SDL)
        foreach(fixture IN ITEMS infinite finite once single composition broken-second-frame)
            configure_file("${TACTIK_ROOT}/tests/giffixtures/${fixture}.gif"
                "${CMAKE_CURRENT_BINARY_DIR}/gif-${fixture}.gif" COPYONLY)
        endforeach()
        configure_file("${TACTIK_ROOT}/tests/giffixtures/infinite.gif"
            "${CMAKE_CURRENT_BINARY_DIR}/gif-Ж-🚀.gif" COPYONLY)
        tactik_portable_test(test_sdl_app_gif sdl_app_gif tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_gif PRIVATE TACTIK_TESTING=1)
        add_test(NAME sdl_app_gif_color COMMAND test_sdl_app_gif)
        add_test(NAME sdl_app_gif_bitmap COMMAND test_sdl_app_gif)
        foreach(variant IN ITEMS sdl_app_gif sdl_app_gif_color sdl_app_gif_bitmap)
            set_tests_properties(${variant} PROPERTIES LABELS gui TIMEOUT 180)
        endforeach()
        set_tests_properties(sdl_app_gif PROPERTIES
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        set_tests_properties(sdl_app_gif_color PROPERTIES
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        set_tests_properties(sdl_app_gif_bitmap PROPERTIES
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        if(WIN32)
            enable_language(RC)
            target_sources(test_sdl_app_gif PRIVATE "${TACTIK_ROOT}/tests/animation.rc"
                "${CMAKE_CURRENT_SOURCE_DIR}/button_image.rc")
            target_include_directories(test_sdl_app_gif PRIVATE "${TACTIK_ROOT}/tests")
        endif()
        tactik_portable_test(test_sdl_app_picture sdl_app_picture tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_picture PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_picture PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_picture_color COMMAND test_sdl_app_picture)
        add_test(NAME sdl_app_picture_bitmap COMMAND test_sdl_app_picture)
        set_tests_properties(sdl_app_picture_color PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        set_tests_properties(sdl_app_picture_bitmap PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        if(WIN32)
            enable_language(RC)
            target_sources(test_sdl_app_picture PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/button_image.rc")
            target_include_directories(test_sdl_app_picture PRIVATE "${TACTIK_ROOT}/tests")
        endif()
        tactik_portable_test(test_sdl_app_slider sdl_app_slider tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_slider PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_slider PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_slider_color COMMAND test_sdl_app_slider)
        set_tests_properties(sdl_app_slider_color PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME sdl_app_slider_bitmap COMMAND test_sdl_app_slider)
        set_tests_properties(sdl_app_slider_bitmap PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        tactik_portable_test(test_sdl_app_spinner sdl_app_spinner tactik_sdl_app_test)
        tactik_portable_test(test_sdl_app_chart sdl_app_chart tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_chart PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_chart PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_spinner PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_spinner PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=missing-spinner-font.ttf")
        tactik_portable_test(test_sdl_app_progress sdl_app_progress tactik_sdl_app_test)
        tactik_portable_test(test_sdl_app_list sdl_app_list tactik_sdl_app_test)
        tactik_portable_test(test_sdl_app_tree sdl_app_tree tactik_sdl_app_test)
        # Porting contract, snapshot/OOM, lifetime and local routing of two windows.
        tactik_portable_test(test_sdl_app_data_drag sdl_app_data_drag_contract
            tactik_sdl_app_test contract)
        target_compile_definitions(test_sdl_app_data_drag PRIVATE TACTIK_TESTING=1)
        foreach(group IN ITEMS snapshot lifetime queue interwindow)
            add_test(NAME sdl_app_data_drag_${group} COMMAND test_sdl_app_data_drag ${group})
        endforeach()
        set_tests_properties(sdl_app_data_drag_contract sdl_app_data_drag_snapshot
            sdl_app_data_drag_lifetime sdl_app_data_drag_queue sdl_app_data_drag_interwindow
            PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_breadcrumb sdl_app_breadcrumb tactik_sdl_app_test)
        # Public closed fields: factories, OOM and mixed layout.
        tactik_portable_test(test_sdl_app_picker sdl_app_picker tactik_sdl_app_test)
        # Make selection and Delete through the actual router, events, reentry and complete OOM reset.
        tactik_portable_test(test_sdl_app_picker_input sdl_app_picker_input tactik_sdl_app_test)
        # Public calendar popup: independent selection, cancellation, events, OOM and owner removal.
        tactik_portable_test(test_sdl_app_picker_popup sdl_app_picker_popup tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_picker_popup PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_picker_popup PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        # Public list popups: nested selection, events, reentry and atomic OOM.
        tactik_portable_test(test_sdl_app_datetime_popup sdl_app_datetime_popup tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_datetime_popup PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_datetime_popup PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        # The actual queue runner and the removal of the page with the child popup before the collector.
        tactik_portable_test(test_sdl_app_datetime_lifetime sdl_app_datetime_lifetime
            tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_datetime_lifetime PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_datetime_lifetime PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        # Each new panel type separately selects OOM replacements of the working date/time popup.
        tactik_portable_test(test_sdl_app_popup_replacement sdl_app_popup_replacement_menu
            tactik_sdl_app_test menu)
        target_compile_definitions(test_sdl_app_popup_replacement PRIVATE TACTIK_TESTING=1)
        add_test(NAME sdl_app_popup_replacement_combo COMMAND test_sdl_app_popup_replacement combo)
        add_test(NAME sdl_app_popup_replacement_number COMMAND test_sdl_app_popup_replacement number)
        set_tests_properties(sdl_app_popup_replacement_menu sdl_app_popup_replacement_combo
            sdl_app_popup_replacement_number PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_picker_input PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_picker_input PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_picker_motion sdl_app_picker_motion tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_picker_motion PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_picker_motion PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_picker PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_picker PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_calendar sdl_app_calendar tactik_sdl_app_test)
        tactik_portable_test(test_sdl_app_calendar_input sdl_app_calendar_input tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_calendar_input PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_calendar_input PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_calendar PRIVATE TACTIK_TESTING=1)
        # A complete memory failure reset with ASan takes about three minutes; save all checks.
        set_tests_properties(sdl_app_calendar PROPERTIES LABELS gui TIMEOUT 600
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_retire sdl_app_retire tactik_sdl_app_test)
        tactik_portable_test(test_sdl_app_tab sdl_app_tab tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_tab PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_tab PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_retire PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_retire PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_breadcrumb PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_breadcrumb PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_breadcrumb_input sdl_app_breadcrumb_input tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_breadcrumb_input PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_breadcrumb_input PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_tree PRIVATE TACTIK_TESTING=1)
        # The general test checks both the empty signature paths and the ListBox as a list wrap.
        tactik_portable_test(test_sdl_app_empty sdl_app_empty tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_empty PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_empty PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_empty_color COMMAND test_sdl_app_empty)
        add_test(NAME sdl_app_empty_bitmap COMMAND test_sdl_app_empty)
        set_tests_properties(sdl_app_empty_color PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        set_tests_properties(sdl_app_empty_bitmap PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        set_tests_properties(sdl_app_tree PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_tree_input sdl_app_tree_input tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_tree_input PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_tree_input PROPERTIES LABELS gui TIMEOUT 120
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_tree_batch sdl_app_tree_batch tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_tree_batch PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_tree_batch PROPERTIES LABELS gui TIMEOUT 120
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_tree_edit sdl_app_tree_edit tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_tree_edit PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_tree_edit PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_tree_color COMMAND test_sdl_app_tree)
        set_tests_properties(sdl_app_tree_color PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME sdl_app_tree_bitmap COMMAND test_sdl_app_tree)
        set_tests_properties(sdl_app_tree_bitmap PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        tactik_portable_test(test_sdl_app_list_edit sdl_app_list_edit tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_list_edit PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_list_edit PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_list PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_list PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_list_color COMMAND test_sdl_app_list)
        set_tests_properties(sdl_app_list_color PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME sdl_app_list_bitmap COMMAND test_sdl_app_list)
        set_tests_properties(sdl_app_list_bitmap PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        target_compile_definitions(test_sdl_app_progress PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_progress PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_progress_color COMMAND test_sdl_app_progress)
        set_tests_properties(sdl_app_progress_color PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME sdl_app_progress_bitmap COMMAND test_sdl_app_progress)
        set_tests_properties(sdl_app_progress_bitmap PROPERTIES LABELS gui TIMEOUT 180
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        tactik_portable_test(test_sdl_app_menu_bar sdl_app_menu_bar tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_menu_bar PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_menu_bar PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_menu_bar_color COMMAND test_sdl_app_menu_bar)
        set_tests_properties(sdl_app_menu_bar_color PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME sdl_app_menu_bar_bitmap COMMAND test_sdl_app_menu_bar)
        set_tests_properties(sdl_app_menu_bar_bitmap PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        tactik_portable_test(test_sdl_app_toggle sdl_app_toggle tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_toggle PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_toggle PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_toggle_color COMMAND test_sdl_app_toggle)
        set_tests_properties(sdl_app_toggle_color PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME sdl_app_toggle_bitmap COMMAND test_sdl_app_toggle)
        set_tests_properties(sdl_app_toggle_bitmap PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        tactik_portable_test(test_sdl_app_choice sdl_app_choice tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_choice PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_choice PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_choice_color COMMAND test_sdl_app_choice)
        set_tests_properties(sdl_app_choice_color PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME sdl_app_choice_bitmap COMMAND test_sdl_app_choice)
        set_tests_properties(sdl_app_choice_bitmap PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        tactik_portable_test(test_sdl_app_button sdl_app_button tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_button PRIVATE TACTIK_TESTING=1)
        if(WIN32)
            # The same real PE fixtures check SDL and the old native resource path.
            enable_language(RC)
            target_sources(test_sdl_app_button PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}/button_image.rc")
            target_include_directories(test_sdl_app_button PRIVATE "${TACTIK_ROOT}/tests")
        endif()
        set_tests_properties(sdl_app_button PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_button_color COMMAND test_sdl_app_button)
        set_tests_properties(sdl_app_button_color PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        add_test(NAME sdl_app_button_bitmap COMMAND test_sdl_app_button)
        set_tests_properties(sdl_app_button_bitmap PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=bitmap-fixture.bdf")
        tactik_portable_test(test_sdl_app_edit_resources sdl_app_edit_resources tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_edit_resources PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_edit_resources PROPERTIES LABELS gui TIMEOUT 30)
        tactik_portable_test(test_sdl_app_edit sdl_app_edit tactik_sdl_app_test)
        tactik_portable_test(test_sdl_app_combo sdl_app_combo tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_combo PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_combo PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        tactik_portable_test(test_sdl_app_number sdl_app_number tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_number PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_number PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        target_compile_definitions(test_sdl_app_edit PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_app_edit PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_edit_color COMMAND test_sdl_app_edit --color)
        set_tests_properties(sdl_app_edit_color PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
        tactik_portable_test(test_sdl_app_label sdl_app_label tactik_sdl_app_test)
        target_compile_definitions(test_sdl_app_label PRIVATE TACTIK_TESTING=1)
        # The block build counter is only needed in the check copy of the text view.
        target_sources(test_sdl_app_label PRIVATE "${TACTIK_ROOT}/src/platform/tkui_label_view.c")
        target_compile_definitions(test_sdl_app_label PRIVATE TACTIK_LABEL_METRICS_TEST=1)
        add_test(NAME sdl_app_label_dirty_tree COMMAND test_sdl_app_label --dirty-tree)
        set_tests_properties(sdl_app_label_dirty_tree PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        set_tests_properties(sdl_app_label PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        add_test(NAME sdl_app_label_color COMMAND test_sdl_app_label --color)
        set_tests_properties(sdl_app_label_color PROPERTIES LABELS gui TIMEOUT 90
            ENVIRONMENT "TACTIK_SDL_FONT=color-fixture.ttf")
    endif()
    if(TARGET tactik_system_text)
        target_compile_definitions(test_sdl_app_font PRIVATE TACTIK_TEST_SYSTEM_FONTS=1)
    endif()
endif()

# These tests use the same static library as the active Windows GUI.
foreach(check IN ITEMS
        unicode app_loop button_visual caret_core choice_core choice_visual toggle_visual field_edit focus_core hit_core layout_core lifetime_core motion_core press_core raster_core
        raster_marks raster_image raster_arc progress_visual spinner_visual slider_visual slider_input gif_clock number_model number_text number_layout number_visual
        system_core theme_core theme_utf8_core tree_core validation_core widget_state)
    tactik_portable_test(test_${check} ${check} tactik_core)
endforeach()
# The FPU environment check uses libm only in test; it is not required by the kernel.
if(UNIX)
    target_link_libraries(test_number_model PRIVATE m)
endif()

tactik_portable_test(test_events_core events_core tactik_core_test)
tactik_portable_test(test_event_snapshot event_snapshot tactik_core_test)
target_compile_definitions(test_event_snapshot PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_file_selection file_selection tactik_core_test)
target_compile_definitions(test_file_selection PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_file_filter file_filter tactik_core_test)
target_compile_definitions(test_file_filter PRIVATE TACTIK_TESTING=1)

# The port snapshot has both encodings independent of the windows and callback.
tactik_portable_test(test_data_payload data_payload tactik_core_test)
target_compile_definitions(test_data_payload PRIVATE TACTIK_TESTING=1)

# The session separately checks generations, thresholds, and ownership transfer before callback.
tactik_portable_test(test_data_drag_core data_drag_core tactik_core_test)
target_compile_definitions(test_data_drag_core PRIVATE TACTIK_TESTING=1)

# One CRT/Unicode script also works without SDL, text and C++ compiler.
tactik_portable_test(test_file file tactik_core_test)
target_compile_definitions(test_file PRIVATE TACTIK_TESTING=1)

tactik_portable_test(test_button_content button_content tactik_core)
tactik_portable_test(test_menu_model menu_model tactik_core_test)

tactik_portable_test(test_combo_edit combo_edit tactik_core_test)
target_compile_definitions(test_combo_edit PRIVATE TACTIK_TESTING=1)

tactik_portable_test(test_combo_completion_core combo_completion_core tactik_core_test)
target_compile_definitions(test_combo_completion_core PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_combo_submit combo_submit tactik_core_test)
target_compile_definitions(test_combo_submit PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_combo_search combo_search tactik_core_test)
target_compile_definitions(test_combo_search PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_list_layout list_layout tactik_core)
tactik_portable_test(test_breadcrumb_layout breadcrumb_layout tactik_core)
tactik_portable_test(test_tab_layout tab_layout tactik_core)
tactik_portable_test(test_toolbar_layout toolbar_layout tactik_core)
tactik_portable_test(test_toolbar_input toolbar_input tactik_core)

tactik_portable_test(test_date_core date_core tactik_core)
tactik_portable_test(test_datetime_model datetime_model tactik_core)
tactik_portable_test(test_datetime_fields datetime_fields tactik_core)
tactik_portable_test(test_datetime_time_fields datetime_time_fields tactik_core)
tactik_portable_test(test_datetime_text datetime_text tactik_core)
tactik_portable_test(test_picker_visual picker_visual tactik_core)

tactik_portable_test(test_calendar_layout calendar_layout tactik_core)

tactik_portable_test(test_calendar_model calendar_model tactik_core)

tactik_portable_test(test_calendar_input calendar_input tactik_core)

tactik_portable_test(test_calendar_hit calendar_hit tactik_core)

tactik_portable_test(test_calendar_visual calendar_visual tactik_core)
tactik_portable_test(test_splitter_layout splitter_layout tactik_core)
tactik_portable_test(test_rating_visual rating_visual tactik_core)
tactik_portable_test(test_scroll_motion scroll_motion tactik_core)
tactik_portable_test(test_list_sort_core list_sort_core tactik_core_test)
target_compile_definitions(test_list_sort_core PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_sort core_sort tactik_core_test)
target_compile_definitions(test_sort PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_list_selection list_selection tactik_core_test)
target_compile_definitions(test_list_selection PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_list_model list_model tactik_core_test)
# The tree model is tested without SDL, fonts, and a window server.
tactik_portable_test(test_tree_model tree_model tactik_core_test)
target_compile_definitions(test_tree_model PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_tree_input tree_input tactik_core_test)
target_compile_definitions(test_tree_input PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_tree_removal tree_removal tactik_core_test)
target_compile_definitions(test_tree_removal PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_tree_navigation tree_navigation tactik_core_test)
target_compile_definitions(test_tree_navigation PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_tree_search tree_search tactik_core_test)
target_compile_definitions(test_tree_search PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_tree_projection tree_projection tactik_core_test)
target_compile_definitions(test_tree_projection PRIVATE TACTIK_TESTING=1)
target_compile_definitions(test_list_model PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_list_source_state list_source_state tactik_core_test)
target_compile_definitions(test_list_source_state PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_combo_model combo_model tactik_core_test)
target_compile_definitions(test_combo_model PRIVATE TACTIK_TESTING=1)

tactik_portable_test(test_slider_model slider_model tactik_core_test)
target_compile_definitions(test_slider_model PRIVATE TACTIK_TESTING=1)
target_compile_definitions(test_menu_model PRIVATE TACTIK_TESTING=1)
configure_file("${TACTIK_ROOT}/third_party/unicode/CaseFolding.txt"
    "${CMAKE_CURRENT_BINARY_DIR}/CaseFolding.txt" COPYONLY)
tactik_portable_test(test_menu_search menu_search tactik_core_test CaseFolding.txt)
target_compile_definitions(test_menu_search PRIVATE TACTIK_TESTING=1)
if(WIN32)
    target_compile_definitions(test_menu_search PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
tactik_portable_test(test_menu_utf8 menu_utf8 tactik_core_test)
target_compile_definitions(test_menu_utf8 PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_menu_layout menu_layout tactik_core)
tactik_portable_test(test_menu_visual menu_visual tactik_core)
tactik_portable_test(test_bitmap_resource bitmap_resource tactik_core_test)
target_compile_definitions(test_bitmap_resource PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_number_edit number_edit tactik_core_test)
tactik_portable_test(test_code_document code_document tactik_core_test)
tactik_portable_test(test_edit_model edit_model tactik_core_test)
tactik_portable_test(test_label_model label_model tactik_core_test)
target_compile_definitions(test_label_model PRIVATE TACTIK_TESTING=1)
tactik_portable_test(test_edit_projection edit_projection tactik_core_test)
tactik_portable_test(test_field_edit_utf8 field_edit_utf8 tactik_core_test)
target_compile_definitions(test_field_edit_utf8 PRIVATE TACTIK_TESTING=1)
if(WIN32)
    # We check the common CRT code without MSVC-specific string functions.
    target_compile_definitions(test_field_edit_utf8 PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
# The relative ASCII name is independent of the argv Windows CRT code page.
configure_file("${TACTIK_ROOT}/third_party/unicode/GraphemeBreakTest.txt"
    "${CMAKE_CURRENT_BINARY_DIR}/GraphemeBreakTest.txt" COPYONLY)
tactik_portable_test(test_grapheme grapheme tactik_core GraphemeBreakTest.txt)
configure_file("${TACTIK_ROOT}/third_party/unicode/WordBreakTest.txt"
    "${CMAKE_CURRENT_BINARY_DIR}/WordBreakTest.txt" COPYONLY)
tactik_portable_test(test_word word tactik_core WordBreakTest.txt)
configure_file("${TACTIK_ROOT}/third_party/unicode/LineBreakTest.txt"
    "${CMAKE_CURRENT_BINARY_DIR}/LineBreakTest.txt" COPYONLY)
tactik_portable_test(test_line_break line_break tactik_core_test LineBreakTest.txt)
target_compile_definitions(test_line_break PRIVATE TACTIK_TESTING=1)
if(WIN32)
    target_compile_definitions(test_grapheme PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(test_word PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_definitions(test_line_break PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_include_directories(test_events_core PRIVATE "${TACTIK_ROOT}/tests")
target_compile_definitions(test_events_core PRIVATE TACTIK_TESTING=1)

tactik_portable_test(test_image_decode image_decode tactik_core_test)
target_include_directories(test_image_decode PRIVATE "${TACTIK_ROOT}/tests")
target_compile_definitions(test_image_decode PRIVATE
    TACTIK_TESTING=1 "TKUI_TEST_ASSET_DIR=\"${TACTIK_ROOT}/tests\"")
if(WIN32)
    target_compile_definitions(test_image_decode PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Self-assembly preserves previous integration checks; root sets OFF by default.
option(TACTIK_TEST_SDL "Build the SDL window service checks" ON)
if(TACTIK_TEST_SDL)
    include("${TACTIK_ROOT}/cmake/TactikSDLPlatform.cmake")
    include("${TACTIK_ROOT}/cmake/TactikSDLApp.cmake")
    # SDL-only regression: repeated init/quit, resize and CPU buffer release queue.
    add_executable(test_sdl_cpu_lifetime "${TACTIK_ROOT}/tests/diagnostics/sdl_cpu_lifetime.c")
    target_link_libraries(test_sdl_cpu_lifetime PRIVATE SDL3::SDL3)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT TACTIK_USE_SYSTEM_SDL)
        target_compile_definitions(test_sdl_cpu_lifetime PRIVATE TACTIK_TEST_NATIVE_WAYLAND=1)
    endif()
    set_target_properties(test_sdl_cpu_lifetime PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    add_test(NAME sdl_cpu_lifetime COMMAND test_sdl_cpu_lifetime 10)
    set_tests_properties(sdl_cpu_lifetime PROPERTIES LABELS gui TIMEOUT 90)
    tactik_portable_test(test_sdl_app_text_events sdl_app_text_events tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_text_events PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_text_events PROPERTIES LABELS gui TIMEOUT 30)
    tactik_portable_test(test_sdl_app sdl_app tactik_sdl_app_test)
    tactik_portable_test(test_sdl_app_grid sdl_app_grid tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_grid PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_grid PROPERTIES LABELS gui TIMEOUT 180
        ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    tactik_portable_test(test_sdl_app_menu sdl_app_menu tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_menu PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_menu PROPERTIES LABELS gui TIMEOUT 30)
    # Classic C99 strings are also checked without text/catalog and without the C++ compiler being included.
    tactik_portable_test(test_sdl_app_strings sdl_app_strings tactik_sdl_app_test)
    tactik_portable_test(test_sdl_app_theme sdl_app_theme tactik_sdl_app_test)
    tactik_portable_test(test_sdl_app_queries sdl_app_queries tactik_sdl_app_test)
    tactik_portable_test(test_sdl_app_message sdl_app_message tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_message PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_message PROPERTIES LABELS gui TIMEOUT 30)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND TARGET PkgConfig::TACTIK_X11_DRAG)
        # The real X11 SDL dialog is checked; Wayland/dummy explicitly skips this native path.
        tactik_portable_test(test_sdl_message_native sdl_message_native tactik_sdl_app_test)
        target_link_libraries(test_sdl_message_native PRIVATE PkgConfig::TACTIK_X11_DRAG)
        set_tests_properties(sdl_message_native PROPERTIES LABELS "gui;native"
            SKIP_RETURN_CODE 77 TIMEOUT 30)
    endif()
    tactik_portable_test(test_sdl_app_file sdl_app_file tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_file PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_file PROPERTIES LABELS gui TIMEOUT 30)
    tactik_portable_test(test_sdl_app_dialog sdl_app_dialog tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_dialog PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_dialog PROPERTIES LABELS gui TIMEOUT 30)
    tactik_portable_test(test_sdl_app_modal sdl_app_modal tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_modal PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_modal PROPERTIES LABELS gui TIMEOUT 30)
    tactik_portable_test(test_sdl_app_window_dialog sdl_app_window_dialog tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_window_dialog PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_window_dialog PROPERTIES LABELS gui TIMEOUT 90)
    tactik_portable_test(test_sdl_app_color sdl_app_color tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_color PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_color PROPERTIES LABELS gui TIMEOUT 120)
    tactik_portable_test(test_sdl_app_font_dialog sdl_app_font_dialog tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_font_dialog PRIVATE TACTIK_TESTING=1)
    if(TACTIK_BUILD_SDL_APP_TEXT AND TARGET tactik_system_text)
        target_compile_definitions(test_sdl_app_font_dialog PRIVATE TACTIK_FONT_DIALOG_TEST=1)
    endif()
    set_tests_properties(sdl_app_font_dialog PROPERTIES LABELS gui TIMEOUT 120)
    tactik_portable_test(test_sdl_app_content sdl_app_content tactik_sdl_app_test)
    target_compile_definitions(test_sdl_app_content PRIVATE TACTIK_TESTING=1)
    # A complete ContentDialog reset in Debug with ASan/UBSan takes about 150 seconds.
    # Debug saves all scripts and checks; Release uses the previous budget.
    set_tests_properties(sdl_app_content PROPERTIES LABELS gui
        TIMEOUT "$<IF:$<CONFIG:Debug>,300,120>")
    if(WIN32)
        # Actual SDK: Deselect and select Unicode paths by both APIs without global input.
        add_test(NAME sdl_app_file_native COMMAND test_sdl_app_file --native)
        set_tests_properties(sdl_app_file_native PROPERTIES LABELS gui TIMEOUT 45)
    endif()
    target_compile_definitions(test_sdl_app_queries PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_queries PROPERTIES LABELS gui TIMEOUT 30)
    target_compile_definitions(test_sdl_app_theme PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_theme PROPERTIES LABELS gui TIMEOUT 30)
    target_compile_definitions(test_sdl_app_strings PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app_strings PROPERTIES LABELS gui TIMEOUT 30)
    if(TACTIK_BUILD_SDL_APP_TEXT)
        set_tests_properties(sdl_app_strings PROPERTIES
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        set_tests_properties(sdl_app_menu PROPERTIES
            ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
    endif()
    target_compile_definitions(test_sdl_app PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_app PROPERTIES LABELS gui TIMEOUT 30)
    if(CMAKE_CXX_COMPILER_LOADED)
        # The C ABI is checked from C++14 without internal headers and SDL main settings.
        add_executable(test_sdl_app_cpp test_sdl_app_cpp.cpp)
        target_link_libraries(test_sdl_app_cpp PRIVATE tactik::sdl_app)
        set_target_properties(test_sdl_app_cpp PROPERTIES
            CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
        if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_compile_options(test_sdl_app_cpp PRIVATE /W4 /WX /utf-8)
        else()
            target_compile_options(test_sdl_app_cpp PRIVATE -Wall -Wextra -Wpedantic -Werror)
        endif()
        add_test(NAME sdl_app_cpp COMMAND test_sdl_app_cpp)
        set_tests_properties(sdl_app_cpp PROPERTIES LABELS gui TIMEOUT 30)
        if(TACTIK_BUILD_SDL_APP_TEXT)
            set_tests_properties(sdl_app_cpp PROPERTIES
                ENVIRONMENT "TACTIK_SDL_FONT=collection-fixture.ttc")
        endif()
    endif()
    tactik_portable_test(test_sdl sdl_window tactik_sdl_platform)
    if(TACTIK_BUILD_X11_POINTER_TARGET AND TARGET PkgConfig::TACTIK_X11_DRAG)
        target_compile_definitions(test_sdl PRIVATE TACTIK_SDL_X11_POINTER_TARGET=1)
        target_link_libraries(test_sdl PRIVATE PkgConfig::TACTIK_X11_DRAG)
    endif()
    set_tests_properties(sdl_window PROPERTIES LABELS gui TIMEOUT 30)
    tactik_portable_test(test_sdl_popup sdl_popup tactik_sdl_platform)
    set_tests_properties(sdl_popup PROPERTIES LABELS gui TIMEOUT 30)
    # The bridge receives the actual snapshots of the SDL queue and routes them to the logical tree.
    tactik_portable_test(test_sdl_input sdl_input tactik_sdl_platform)
    set_tests_properties(sdl_input PROPERTIES LABELS gui TIMEOUT 30)
    # The canvas uses the same source; a separate allocator allows you to test the resize failure.
    tactik_portable_test(test_sdl_canvas sdl_canvas tactik_sdl_platform_test)
    # The command adapter does not create windows and is also tested without a display.
    tactik_portable_test(test_sdl_edit sdl_edit tactik_sdl_platform_test)
    # The session links the command adapter to the actual IME of the window and the test allocator.
    tactik_portable_test(test_sdl_edit_session sdl_edit_session tactik_sdl_platform_test)
    tactik_portable_test(test_sdl_loop sdl_loop tactik_sdl_platform)
    set_tests_properties(sdl_loop PROPERTIES LABELS gui TIMEOUT 30)
    tactik_portable_test(test_sdl_preferences sdl_preferences tactik_sdl_platform)
    set_tests_properties(sdl_preferences PROPERTIES LABELS gui TIMEOUT 30)
    if(TACTIK_BUILD_GSETTINGS AND TARGET PkgConfig::TACTIK_GIO)
        find_program(TACTIK_GLIB_COMPILE_SCHEMAS glib-compile-schemas REQUIRED)
        tactik_portable_test(test_gsettings_preferences gsettings_preferences tactik_sdl_platform)
        # Individual processes isolate the GIO cache and different key types of the same schema id.
        set_tests_properties(gsettings_preferences PROPERTIES
            ENVIRONMENT "GSETTINGS_BACKEND=memory;G_DEBUG=fatal-warnings" TIMEOUT 15)
        target_link_libraries(test_gsettings_preferences PRIVATE PkgConfig::TACTIK_GIO)
        foreach(fixture IN ITEMS full partial absent)
            set(schema_directory "${CMAKE_CURRENT_BINARY_DIR}/gsettings/${fixture}")
            file(MAKE_DIRECTORY "${schema_directory}")
            configure_file("gsettings/${fixture}/org.tactik.test.gschema.xml"
                "${schema_directory}/org.tactik.test.gschema.xml" COPYONLY)
            execute_process(COMMAND "${TACTIK_GLIB_COMPILE_SCHEMAS}" --strict "${schema_directory}"
                COMMAND_ERROR_IS_FATAL ANY)
            add_test(NAME "gsettings_preferences_${fixture}"
                COMMAND test_gsettings_preferences "${schema_directory}" "${fixture}")
            set_tests_properties("gsettings_preferences_${fixture}" PROPERTIES
                ENVIRONMENT "GSETTINGS_BACKEND=memory;G_DEBUG=fatal-warnings" TIMEOUT 15)
        endforeach()
        add_test(NAME sdl_gsettings_integration COMMAND test_sdl_preferences)
        set(gsettings_test_environment
            "SDL_VIDEODRIVER=dummy" "XDG_CURRENT_DESKTOP=GNOME" "GSETTINGS_BACKEND=memory"
            "GSETTINGS_SCHEMA_DIR=${CMAKE_CURRENT_BINARY_DIR}/gsettings/full"
            "G_DEBUG=fatal-warnings" "TACTIK_TEST_GSETTINGS=1")
        set_tests_properties(sdl_gsettings_integration PROPERTIES TIMEOUT 30
            ENVIRONMENT "${gsettings_test_environment}")
    endif()
    target_include_directories(test_sdl_edit_session PRIVATE "${TACTIK_ROOT}/tests")
    target_compile_definitions(test_sdl_edit_session PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_edit_session PROPERTIES LABELS gui TIMEOUT 30)
    if(WIN32)
        target_compile_definitions(test_sdl_edit PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    target_include_directories(test_sdl_canvas PRIVATE "${TACTIK_ROOT}/tests")
    target_compile_definitions(test_sdl_canvas PRIVATE TACTIK_TESTING=1)
    set_tests_properties(sdl_canvas PROPERTIES LABELS gui TIMEOUT 30)
endif()

set(tactik_text_default ON)
if(WIN32)
    set(tactik_text_default OFF)
endif()
option(TACTIK_TEST_TEXT "Build the portable text prototype checks" ${tactik_text_default})
if(TACTIK_TEST_TEXT)
    # The same library is checked as the one obtained by the user add_subdirectory.
    include("${TACTIK_ROOT}/cmake/TactikText.cmake")
    tactik_portable_test(test_text text tactik::text)
    configure_file("${TACTIK_ROOT}/tests/fonts/caret-fixture.ttf"
        "${CMAKE_CURRENT_BINARY_DIR}/caret-fixture.ttf" COPYONLY)
    # Own TTC collection and independent TTF second-person benchmark.
    configure_file("${TACTIK_ROOT}/tests/fonts/collection-fixture.ttc"
        "${CMAKE_CURRENT_BINARY_DIR}/collection-fixture.ttc" COPYONLY)
    configure_file("${TACTIK_ROOT}/tests/fonts/collection-alternate.ttf"
        "${CMAKE_CURRENT_BINARY_DIR}/collection-alternate.ttf" COPYONLY)
    # Unicode-name checks the UTF-8 CRT path, including Windows with a different code page.
    configure_file("${TACTIK_ROOT}/tests/fonts/caret-fixture.ttf"
        "${CMAKE_CURRENT_BINARY_DIR}/fallback-Ж.ttf" COPYONLY)
    tactik_portable_test(test_text_gdef text_gdef tactik::text)
    configure_file("${TACTIK_ROOT}/tests/fonts/decoration-fixture.ttf"
        "${CMAKE_CURRENT_BINARY_DIR}/decoration-fixture.ttf" COPYONLY)
    tactik_portable_test(test_text_decorations text_decorations tactik::text)
    tactik_portable_test(test_text_fallback text_fallback tactik::text)
    configure_file("${TACTIK_ROOT}/tests/fonts/color-fixture.ttf"
        "${CMAKE_CURRENT_BINARY_DIR}/color-fixture.ttf" COPYONLY)
    tactik_portable_test(test_text_color text_color tactik::text)
    configure_file("${TACTIK_ROOT}/tests/fonts/bitmap-fixture.bdf"
        "${CMAKE_CURRENT_BINARY_DIR}/bitmap-fixture.bdf" COPYONLY)
    tactik_portable_test(test_text_bitmap text_bitmap tactik::text)
    tactik_portable_test(test_text_font_cache text_font_cache tactik::text)
    tactik_portable_test(test_text_block text_block tactik::text)
    tactik_portable_test(test_text_paragraph text_paragraph tactik::text)
    tactik_portable_test(test_text_wrap text_wrap tactik::text)
    tactik_portable_test(test_text_ellipsis text_ellipsis tactik::text)
    tactik_portable_test(test_code_view code_view tactik_core_test)
    target_link_libraries(test_code_view PRIVATE tactik::text)
    tactik_portable_test(test_edit_view edit_view tactik_core_test)
    target_link_libraries(test_edit_view PRIVATE tactik::text)
    tactik_portable_test(test_label_view label_view tactik_core_test)
    target_link_libraries(test_label_view PRIVATE tactik::text)
    target_compile_definitions(test_label_view PRIVATE TACTIK_TESTING=1)
    # The signature cache checks normalization and transactions; shaping/ellipsis/placement are already common.
    tactik_portable_test(test_caption_view caption_view tactik_core_test)
    target_link_libraries(test_caption_view PRIVATE tactik::text)
    target_compile_definitions(test_caption_view PRIVATE TACTIK_TESTING=1)
    add_test(NAME caption_view_color COMMAND test_caption_view color-fixture.ttf)
    add_test(NAME caption_view_bitmap COMMAND test_caption_view bitmap-fixture.bdf)
    tactik_portable_test(test_slider_view slider_view tactik_core_test)
    target_link_libraries(test_slider_view PRIVATE tactik::text)
    target_compile_definitions(test_slider_view PRIVATE TACTIK_TESTING=1)
    add_test(NAME slider_view_color COMMAND test_slider_view color-fixture.ttf)
    add_test(NAME slider_view_bitmap COMMAND test_slider_view bitmap-fixture.bdf)
    if(TACTIK_TEST_SDL)
        # The text is involved in the existing comparison of the CPU frame with the actual SDL surface.
        target_link_libraries(test_sdl_canvas PRIVATE tactik::text)
        target_compile_definitions(test_sdl_canvas PRIVATE TACTIK_CANVAS_TEXT=1)
        # The actual composer is connected to the same router and CPU canvas.
        tactik_portable_test(test_sdl_edit_control sdl_edit_control tactik_sdl_editor_test)
        target_include_directories(test_sdl_edit_control PRIVATE "${TACTIK_ROOT}/tests")
        target_compile_definitions(test_sdl_edit_control PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_edit_control PROPERTIES LABELS gui TIMEOUT 30)
        tactik_portable_test(test_sdl_edit_font sdl_edit_font tactik_sdl_editor_test)
        target_compile_definitions(test_sdl_edit_font PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_edit_font PROPERTIES LABELS gui TIMEOUT 30)
        tactik_portable_test(test_sdl_label sdl_label tactik_sdl_label_test)
        target_compile_definitions(test_sdl_label PRIVATE TACTIK_TESTING=1)
        set_tests_properties(sdl_label PROPERTIES LABELS gui TIMEOUT 30)
        if(WIN32)
            target_compile_definitions(test_sdl_edit_control PRIVATE _CRT_SECURE_NO_WARNINGS)
        endif()
    endif()
endif()

if(TACTIK_BUILD_FONT_LOCATOR)
    # The directory is checked without SDL/display; the text is only needed to check the returned file.
    include("${TACTIK_ROOT}/cmake/TactikFontLocator.cmake")
    tactik_portable_test(test_font_locator font_locator tactik_font_locator_test)
    target_compile_definitions(test_font_locator PRIVATE TACTIK_TESTING=1)
    if(TARGET tactik_text)
        configure_file("${TACTIK_ROOT}/tests/fonts/caret-fixture.ttf"
            "${CMAKE_CURRENT_BINARY_DIR}/caret-fixture.ttf" COPYONLY)
        target_link_libraries(test_font_locator PRIVATE tactik_system_text_test)
        target_compile_definitions(test_font_locator PRIVATE TACTIK_LOCATOR_TEXT_TEST=1)
    endif()
    if(NOT WIN32)
        # The locked Fontconfig directory checks for TTC index and no coverage independently of the OS.
        set(tactik_font_fixture_directory "${CMAKE_CURRENT_BINARY_DIR}/fontconfig-fixture-fonts")
        set(tactik_font_fixture_cache "${CMAKE_CURRENT_BINARY_DIR}/fontconfig-fixture-cache")
        file(MAKE_DIRECTORY "${tactik_font_fixture_directory}" "${tactik_font_fixture_cache}")
        configure_file("${TACTIK_ROOT}/tests/fonts/collection-fixture.ttc"
            "${tactik_font_fixture_directory}/collection-fixture.ttc" COPYONLY)
        foreach(kind IN ITEMS directory cache)
            # Paths with &, < and > remain XML text, not markup/references on entities.
            set(tactik_font_fixture_${kind}_xml "${tactik_font_fixture_${kind}}")
            string(REPLACE "&" "&amp;" tactik_font_fixture_${kind}_xml
                "${tactik_font_fixture_${kind}_xml}")
            string(REPLACE "<" "&lt;" tactik_font_fixture_${kind}_xml
                "${tactik_font_fixture_${kind}_xml}")
            string(REPLACE ">" "&gt;" tactik_font_fixture_${kind}_xml
                "${tactik_font_fixture_${kind}_xml}")
        endforeach()
        configure_file("${TACTIK_ROOT}/tests/fonts/fontconfig-fixture.conf.in"
            "${CMAKE_CURRENT_BINARY_DIR}/fontconfig-fixture.conf" @ONLY)
        add_test(NAME font_locator_fixture COMMAND test_font_locator --fixture)
        set_tests_properties(font_locator_fixture PROPERTIES
            ENVIRONMENT "FONTCONFIG_FILE=${CMAKE_CURRENT_BINARY_DIR}/fontconfig-fixture.conf")
    endif()
endif()

# Common full demo strings do not require a window system or text stack.
include("${TACTIK_ROOT}/cmake/TactikDemoAssets.cmake")
tactik_portable_test(test_demo_assets demo_assets tactik_core)
target_link_libraries(test_demo_assets PRIVATE tactik_demo_assets)
configure_file("${TACTIK_ROOT}/examples/shared/picture_sample.bmp" "demo-picture.bmp" COPYONLY)
configure_file("${TACTIK_ROOT}/examples/shared/orbit.gif" "demo-animation.gif" COPYONLY)
tactik_portable_test(test_demo_text demo_text tactik_core)
include("${TACTIK_ROOT}/cmake/TactikDemoSettings.cmake")
tactik_portable_test(test_demo_settings demo_settings tactik_core)
target_link_libraries(test_demo_settings PRIVATE tactik_demo_settings)
set_tests_properties(demo_settings PROPERTIES
    ENVIRONMENT "TACTIK_DEMO_SETTINGS_PATH=demo-settings-test.bin;TACTIK_DEMO_DISABLE_SETTINGS=1")
if(TACTIK_BUILD_SDL_APP_TEXT)
    # Opt-in performance measurements use an actual desktop surface and no pass/fail timing limit.
    add_executable(benchmark_ui EXCLUDE_FROM_ALL benchmark_ui.c)
    target_compile_definitions(benchmark_ui PRIVATE TACTIK_SDL_APP_TEXT=1)
    if(TARGET tactik_accesskit)
        target_compile_definitions(benchmark_ui PRIVATE TACTIK_ACCESSIBILITY=1)
    endif()
    target_link_libraries(benchmark_ui PRIVATE tactik::sdl_app)
    tactik_compile_options(benchmark_ui)
    # The form is launched by an external UIA/AT-SPI client in its own interactive session.
    add_executable(accessibility_form accessibility_form.c)
    target_link_libraries(accessibility_form PRIVATE tactik::sdl_app)
    tactik_compile_options(accessibility_form)
    add_executable(test_demo_settings_cpp test_demo_settings_cpp.cpp)
    target_link_libraries(test_demo_settings_cpp PRIVATE tactik_demo_settings tactik::sdl_app)
    target_compile_features(test_demo_settings_cpp PRIVATE cxx_std_14)
    tactik_compile_options(test_demo_settings_cpp)
    add_test(NAME demo_settings_cpp COMMAND test_demo_settings_cpp)
    set_tests_properties(demo_settings_cpp PROPERTIES ENVIRONMENT
        "TACTIK_DEMO_SETTINGS_PATH=demo-настройки-cpp.bin;TACTIK_DEMO_DISABLE_SETTINGS=0")
endif()
if(CMAKE_CXX_COMPILER_LOADED)
    add_executable(test_demo_text_cpp test_demo_text_cpp.cpp)
    target_link_libraries(test_demo_text_cpp PRIVATE tactik_core)
    set_target_properties(test_demo_text_cpp PROPERTIES
        CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(test_demo_text_cpp PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(test_demo_text_cpp PRIVATE -Wall -Wextra -Wpedantic -Werror)
    endif()
    add_test(NAME demo_text_cpp COMMAND test_demo_text_cpp)
endif()
