## @file TactikSystemText.cmake
## @brief An explicit composition of text and directory without a reverse dependency in each of the targets.
include_guard(GLOBAL)
## @brief Creates an adapter with a standard or test directory allocator.
## @param target The static target to create.
## @param locator The existing system directory target.
## @return returns nothing; dependencies are added only to adapter users.
function(tactik_add_system_text target locator)
    add_library(${target} STATIC "${TACTIK_FONT_LOCATOR_ROOT}/src/platform/tkui_system_text.c")
    target_link_libraries(${target} PUBLIC tactik::text ${locator})
    set_target_properties(${target} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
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
tactik_add_system_text(tactik_system_text tactik::font_locator)
add_library(tactik::system_text ALIAS tactik_system_text)
if(BUILD_TESTING)
    tactik_add_system_text(tactik_system_text_test tactik_font_locator_test)
endif()
