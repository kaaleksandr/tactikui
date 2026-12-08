## @file CMakeLists.txt
## @brief Library configuration, examples and tests on C99/C++14 with a normal CRT.
## @note SDL GUI is enabled by default; independent kernel is selected via TACTIK_BUILD_GUI=OFF.
cmake_minimum_required(VERSION 3.20)
include(cmake/TactikVersion.cmake)
tactik_get_project_version(tactik_version)
project(TactikUI VERSION "${tactik_version}" LANGUAGES C)

option(TACTIK_BUILD_GUI "Build the complete SDL GUI backend by default" ON)
option(TACTIK_BUILD_EXAMPLES "Build the C99 and C++14 examples" ON)
# Accept OFF in existing build caches and diagnose requests for the retired backend.
option(TACTIK_BUILD_NATIVE_UI "Removed HWND backend; only OFF is supported" OFF)
if(TACTIK_BUILD_NATIVE_UI)
    message(FATAL_ERROR "The HWND/GDI backend has been removed. Use the default SDL GUI, or TACTIK_BUILD_GUI=OFF for core.")
endif()
set(tactik_sdl_examples_default OFF)
if(TACTIK_BUILD_GUI AND TACTIK_BUILD_EXAMPLES)
    set(tactik_sdl_examples_default ON)
endif()
option(TACTIK_BUILD_SDL_EXAMPLES "Build SDL examples in C99 and C++14" ${tactik_sdl_examples_default})
option(TACTIK_BUILD_FONT_LOCATOR "Build optional system font lookup" ${TACTIK_BUILD_GUI})
if(TACTIK_BUILD_SDL_EXAMPLES OR (WIN32 AND TACTIK_BUILD_FONT_LOCATOR))
    # C++ is required for SDL examples/Windows directory; the regular kernel and Linux directory remain C99.
    enable_language(CXX)
endif()
# Disabling the GUI keeps the possibility to explicitly select individual integration modules.
option(TACTIK_TEST_SDL "Build the SDL window service checks" ${TACTIK_BUILD_GUI})
option(TACTIK_TEST_TEXT "Build portable text checks" ${TACTIK_BUILD_GUI})
option(TACTIK_BUILD_SDL_PLATFORM "Build SDL window, input and CPU canvas services" ${TACTIK_BUILD_GUI})
option(TACTIK_BUILD_TEXT "Build the portable text library" ${TACTIK_BUILD_GUI})
option(TACTIK_BUILD_SDL_APP "Build the public SDL app/window backend" ${TACTIK_BUILD_GUI})
option(TACTIK_BUILD_SDL_APP_TEXT "Build text resources for the public SDL backend" ${TACTIK_BUILD_GUI})
option(TACTIK_BUILD_IME_ACCEPTANCE "Build the interactive real IME acceptance scene" OFF)
option(TACTIK_INSTALL_SDL "Install the complete SDL C/C++ package component" ${TACTIK_BUILD_GUI})
if(TACTIK_BUILD_GUI AND NOT TACTIK_BUILD_SDL_APP_TEXT)
    message(FATAL_ERROR "TACTIK_BUILD_GUI requires TACTIK_BUILD_SDL_APP_TEXT=ON. For core or individual modules use TACTIK_BUILD_GUI=OFF in a fresh build directory.")
endif()
if(TACTIK_INSTALL_SDL AND NOT TACTIK_BUILD_SDL_APP_TEXT)
    message(FATAL_ERROR "TACTIK_INSTALL_SDL requires TACTIK_BUILD_SDL_APP_TEXT=ON.")
endif()

# The bit rate is determined by the toolchain; mandatory x86 is only enabled by explicit choice.
option(TACTIK_REQUIRE_X86 "Require an explicitly selected Windows x86 target" OFF)
option(TACTIK_WARNINGS_AS_ERRORS "Treat project compiler warnings as errors" ON)
include(CTest)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

if(TACTIK_REQUIRE_X86 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The selected toolchain must target x86.")
endif()

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A static CRT reduces the Windows suite, but its version must support the target OS.
# The user can explicitly select the DLL option before connecting the project.
if(WIN32 AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Clang/MSVC ABI adds EMBED after user flags. Manifest selection is portable
# in each target so that your own app.rc demo does not duplicate the automatically created resource.
if(WIN32 AND CMAKE_C_COMPILER_ID STREQUAL "Clang" AND
   CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    foreach(language C CXX)
        string(REPLACE "-Xlinker /MANIFEST:EMBED" ""
            CMAKE_${language}_LINK_EXECUTABLE "${CMAKE_${language}_LINK_EXECUTABLE}")
    endforeach()
endif()

include(cmake/TactikCompileOptions.cmake)

# The common core is used by SDL components and independent checks without display.
include(cmake/TactikCore.cmake)
if(TACTIK_BUILD_SDL_PLATFORM OR TACTIK_TEST_SDL OR TACTIK_BUILD_SDL_APP OR TACTIK_BUILD_SDL_APP_TEXT)
    include(cmake/TactikSDLPlatform.cmake)
endif()
if(TACTIK_BUILD_TEXT OR TACTIK_TEST_TEXT)
    include(cmake/TactikText.cmake)
endif()
if(TACTIK_BUILD_FONT_LOCATOR)
    include(cmake/TactikFontLocator.cmake)
endif()
if(TACTIK_BUILD_SDL_APP OR TACTIK_BUILD_SDL_APP_TEXT)
    include(cmake/TactikSDLApp.cmake)
endif()
if(TACTIK_BUILD_SDL_APP_TEXT)
    include(cmake/TactikSDLPublic.cmake)
endif()
if(BUILD_TESTING)
    add_subdirectory(tests/portability)
endif()
if(TACTIK_BUILD_SDL_EXAMPLES)
    include(cmake/TactikSDLExamples.cmake)
endif()
if(TACTIK_BUILD_IME_ACCEPTANCE)
    include(cmake/TactikIMEAcceptance.cmake)
endif()

# The kernel is installed separately; its presence does not make the full GUI available in Linux.
install(TARGETS tactik_core EXPORT TactikUITargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(DIRECTORY src/core/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/tactik/core"
    FILES_MATCHING PATTERN "*.h" PATTERN "*_internal.h" EXCLUDE)
install(FILES src/tkui_image_decode.h DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/tactik/core")
install(DIRECTORY include/ DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(FILES "${TACTIK_CORE_GENERATED_INCLUDE}/tactik/version.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/tactik")
include(cmake/TactikDocumentation.cmake)
install(FILES third_party/stb/LICENSE
    DESTINATION "${CMAKE_INSTALL_DOCDIR}/third_party/stb")
install(FILES third_party/unicode/LICENSE.txt
    DESTINATION "${CMAKE_INSTALL_DOCDIR}/third_party/unicode")

set(tactik_package_directory "${CMAKE_INSTALL_LIBDIR}/cmake/TactikUI")
if(TACTIK_INSTALL_SDL)
    include(cmake/TactikSDLInstall.cmake)
endif()
configure_package_config_file(cmake/TactikUIConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/TactikUIConfig.cmake"
    INSTALL_DESTINATION "${tactik_package_directory}")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/TactikUIConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMinorVersion)
install(EXPORT TactikUITargets
    FILE TactikUITargets.cmake
    NAMESPACE tactik::
    DESTINATION "${tactik_package_directory}")
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/TactikUIConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/TactikUIConfigVersion.cmake"
    DESTINATION "${tactik_package_directory}")
