## @file GenerateAPILinkCheck.cmake
## @brief Creates a C99/C++14 check for all functions of the public SDL C ABI.
## @param TACTIK_API_INCLUDE Directory of public headers include/tactik; required.
## @param TACTIK_API_OUTPUT Directory of two source files to be created; required, within build.
## @return Creates api-link.c/cpp; empty set or missing header will interrupt the build.
cmake_minimum_required(VERSION 3.20)

if(NOT DEFINED TACTIK_API_INCLUDE OR NOT DEFINED TACTIK_API_OUTPUT)
    message(FATAL_ERROR "TACTIK_API_INCLUDE and TACTIK_API_OUTPUT are required")
endif()

set(symbols)
foreach(header IN ITEMS tui.h tkui_utf8.h tkui_code_editor.h tkui_code_document.h tkui_code_syntax.h tkui_code_view.h tkui_system.h)
    file(READ "${TACTIK_API_INCLUDE}/${header}" contents)
    # Comments may contain example calls; they are not ABI announcements.
    string(REGEX REPLACE "/\\*([^*]|\\*+[^*/])*\\*+/" "" contents "${contents}")
    string(REGEX REPLACE "//[^\n]*" "" contents "${contents}")
    string(REGEX MATCHALL "tkui_[A-Za-z0-9_]+[ \t\r\n]*\\([^;{}]*\\)[ \t\r\n]*;"
        declarations "${contents}")
    foreach(declaration IN LISTS declarations)
        # The returned callback type before (*name) is not the function name.
        if(declaration MATCHES "^tkui_[A-Za-z0-9_]+[ \t\r\n]*\\([ \t\r\n]*\\*")
            continue()
        endif()
        string(REGEX MATCH "^tkui_[A-Za-z0-9_]+" symbol "${declaration}")
        if(symbol)
            list(APPEND symbols "${symbol}")
        endif()
    endforeach()
endforeach()
list(REMOVE_DUPLICATES symbols)
list(SORT symbols)
list(LENGTH symbols symbol_count)
if(symbol_count LESS 500)
    message(FATAL_ERROR "Unexpectedly small public ABI: ${symbol_count} functions")
endif()

set(source [=[/** @file api-link.c @brief Verifies that every public C ABI symbol links without a display. */
#ifdef __cplusplus
#include <tactik/tkui_utf8.hpp>
#else
#include <tactik/tkui_utf8.h>
#endif
#include <tactik/tkui_system.h>
#include <stddef.h>

/** @brief General type is used only for storage of addresses; call through it is forbidden. */
typedef void (*tkui_api_function)(void);

/* Volatile reading saves linker links also when optimizing Release. */
static tkui_api_function const volatile functions[] = {
]=])
foreach(symbol IN LISTS symbols)
    string(APPEND source "    (tkui_api_function)${symbol},\n")
endforeach()
string(APPEND source [=[};

/**
 * @brief Reads the addresses of all functions without calling SDL, GUI and custom callbacks.
 * @return Zero for full ABI, unit at zero address; missing symbol gives link failure.
 */
int main(void)
{
    size_t index;
    for (index = 0; index < sizeof(functions) / sizeof(functions[0]); ++index)
    {
        if (!functions[index])
        {
            return 1;
        }
    }
    return 0;
}
]=])
file(MAKE_DIRECTORY "${TACTIK_API_OUTPUT}")
file(WRITE "${TACTIK_API_OUTPUT}/api-link.c" "${source}")
file(WRITE "${TACTIK_API_OUTPUT}/api-link.cpp" "${source}")
message(STATUS "Public SDL ABI link checks: ${symbol_count} functions")
