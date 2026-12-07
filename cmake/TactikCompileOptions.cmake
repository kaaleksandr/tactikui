## @file TactikCompileOptions.cmake
## @brief Sets compiler options shared by the library and examples.

## @brief Assigns warnings, stack protection, and platform definitions to the specified target.
## @param target The name of an existing library or program.
## @return Returns nothing; changes the compilation parameters of the specified target.
function(tactik_compile_options target)
    if(WIN32)
        target_compile_definitions(${target} PRIVATE
            WINVER=0x0601 _WIN32_WINNT=0x0601 UNICODE _UNICODE)
    endif()
    if(CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC" OR CMAKE_C_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /W4 /utf-8 /GS)
        if(TACTIK_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    elseif(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -fstack-protector-strong)
        if(TACTIK_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
        if(CMAKE_C_COMPILER_ID STREQUAL "Clang")
            target_compile_options(${target} PRIVATE
                "$<$<COMPILE_LANGUAGE:C>:-pedantic-errors>"
                -Wno-language-extension-token)
        endif()
    endif()
endfunction()
