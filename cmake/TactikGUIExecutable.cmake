## @file TactikGUIExecutable.cmake
## @brief General configuration of GUI programs with a portable main and standard CRT.
include_guard(GLOBAL)

## @brief Configures an existing program as a GUI PE on Windows.
## @param target The name of an existing executable target with a normal main, not WinMain.
## @return returns nothing; on other OSes the target parameters are preserved.
function(tactik_gui_executable target)
    if(WIN32)
        # GUI PE calls the regular mainCRTStartup with cookie and exit through CRT.
        set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE TRUE)
        if(MSVC OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
            target_link_options(${target} PRIVATE
                /SUBSYSTEM:WINDOWS,6.01 /ENTRY:mainCRTStartup /MANIFEST:EMBED)
        else()
            target_link_options(${target} PRIVATE
                "LINKER:SHELL:/SUBSYSTEM:WINDOWS,6.01"
                "LINKER:/ENTRY:mainCRTStartup" "LINKER:/MANIFEST:EMBED")
        endif()
    endif()
endfunction()
