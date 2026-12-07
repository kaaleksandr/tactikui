## @file TactikAccessibility.cmake
## @brief Connects one version of the semantic tree and Windows UIA and Linux AT-SPI adapters.
include_guard(GLOBAL)
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
set(TACTIK_ACCESSKIT_ARCHIVE
    "https://github.com/AccessKit/accesskit-c/releases/download/0.13.0/accesskit-c-0.13.0.zip"
    CACHE STRING "AccessKit C 0.13.0 release archive or local file")
set(tactik_accesskit_archive "${TACTIK_ACCESSKIT_ARCHIVE}")
if(EXISTS "${tactik_accesskit_archive}")
    # Support local archive cache and Windows paths with backslashes.
    get_filename_component(tactik_accesskit_archive "${tactik_accesskit_archive}" ABSOLUTE)
    file(TO_CMAKE_PATH "${tactik_accesskit_archive}" tactik_accesskit_archive)
endif()
FetchContent_Declare(tactik_accesskit URL "${tactik_accesskit_archive}"
    URL_HASH SHA256=539b309831378bd15c9d6535bb843aad74559369e3c1b36bc02390933e4c5f93
    SOURCE_SUBDIR unused)
FetchContent_MakeAvailable(tactik_accesskit)
set(rust_build "${CMAKE_BINARY_DIR}/accesskit-rust")
set(tactik_accesskit_system m pthread ${CMAKE_DL_LIBS})
set(triple native)
set(archive_name "release/libaccesskit.a")
if(WIN32)
    # Rust 1.77.2 with static CRT preserves Windows 7 imports.
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(triple i686-pc-windows-msvc)
    else()
        set(triple x86_64-pc-windows-msvc)
    endif()
    set(rust_options --windows)
    set(archive_name "${triple}/release/accesskit.lib")
    set(tactik_accesskit_system uiautomationcore oleaut32 bcrypt userenv ntdll ws2_32)
endif()
set(TACTIK_ACCESSKIT_LIBRARY "" CACHE FILEPATH "Prebuilt patched AccessKit archive for the target")
set(tactik_accesskit_library "${TACTIK_ACCESSKIT_LIBRARY}")
if(NOT tactik_accesskit_library)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    find_program(tactik_rustup rustup REQUIRED)
    set(helper "${CMAKE_CURRENT_LIST_DIR}/../tools/build-accesskit.py")
    set(patches "${CMAKE_CURRENT_LIST_DIR}/../third_party/accesskit")
    set(tactik_accesskit_library "${rust_build}/${archive_name}")
    add_custom_command(OUTPUT "${tactik_accesskit_library}"
        COMMAND "${Python3_EXECUTABLE}" "${helper}" "${tactik_accesskit_SOURCE_DIR}"
            "${rust_build}" "${triple}" ${rust_options}
        DEPENDS "${helper}" "${tactik_accesskit_SOURCE_DIR}/Cargo.lock"
            "${patches}/accesskit_windows.patch" "${patches}/accesskit_unix.patch"
            "${patches}/accesskit_atspi_common.patch" "${patches}/accesskit_consumer.patch"
        VERBATIM)
    add_custom_target(tactik_accesskit_build DEPENDS "${tactik_accesskit_library}")
endif()
add_library(tactik_accesskit STATIC IMPORTED GLOBAL)
set_target_properties(tactik_accesskit PROPERTIES IMPORTED_LOCATION "${tactik_accesskit_library}"
    INTERFACE_INCLUDE_DIRECTORIES "${tactik_accesskit_SOURCE_DIR}/include"
    INTERFACE_LINK_LIBRARIES "${tactik_accesskit_system}")
if(TARGET tactik_accesskit_build)
    add_dependencies(tactik_accesskit tactik_accesskit_build)
endif()
