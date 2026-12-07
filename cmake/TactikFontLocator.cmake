## @file TactikFontLocator.cmake
## @brief Separate optional font search: Fontconfig Linux, DirectWrite Windows system.
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/TactikCore.cmake")
get_filename_component(TACTIK_FONT_LOCATOR_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
if(WIN32)
    enable_language(CXX)
    set(tactik_font_locator_provider "${TACTIK_FONT_LOCATOR_ROOT}/src/platform/tkui_font_locator_win.cpp")
    # Basic DirectWrite is loaded only when you create a directory from the Windows system folder.
    set(tactik_font_locator_dependency "")
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(TACTIK_FONTCONFIG REQUIRED IMPORTED_TARGET "fontconfig>=2.11.91")
    set(tactik_font_locator_provider "${TACTIK_FONT_LOCATOR_ROOT}/src/platform/tkui_font_locator_fc.c")
    set(tactik_font_locator_dependency PkgConfig::TACTIK_FONTCONFIG)
endif()

## @brief Creates a normal or test directory with the same C ABI.
## @param target The name of the library to create.
## @param core The target of the normal or test kernel allocator.
## @return returns nothing; text/SDL does not get dependencies unless explicitly linked to a directory.
function(tactik_add_font_locator target core)
    add_library(${target} STATIC
        "${TACTIK_FONT_LOCATOR_ROOT}/src/platform/tkui_font_locator.c"
        ${tactik_font_locator_provider})
    target_link_libraries(${target} PUBLIC ${core})
    if(tactik_font_locator_dependency)
        target_link_libraries(${target} PRIVATE ${tactik_font_locator_dependency})
    endif()
    target_include_directories(${target} PUBLIC
        "$<BUILD_INTERFACE:${TACTIK_FONT_LOCATOR_ROOT}/src/platform>")
    set_target_properties(${target} PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF
        CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    if(WIN32)
        target_compile_definitions(${target} PRIVATE WINVER=0x0601 _WIN32_WINNT=0x0601)
    endif()
    if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /W4 /utf-8 /GS)
        if(TACTIK_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -fstack-protector-strong)
        if(WIN32)
            # __uuidof is only needed by the C++ COM adapter of the basic Windows 7 SDK.
            target_compile_options(${target} PRIVATE -Wno-language-extension-token)
        endif()
        if(TACTIK_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()
tactik_add_font_locator(tactik_font_locator tactik_core)
add_library(tactik::font_locator ALIAS tactik_font_locator)
if(BUILD_TESTING)
    tactik_add_font_locator(tactik_font_locator_test tactik_core_test)
endif()
if(TARGET tactik_text)
    include("${CMAKE_CURRENT_LIST_DIR}/TactikSystemText.cmake")
endif()
