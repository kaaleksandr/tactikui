## @file CMakeLists.txt
## @brief Builds official FreeType/HarfBuzz from verified sources without optional deps.
cmake_minimum_required(VERSION 3.20)
project(TactikTextDependencies LANGUAGES C CXX)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Static text dependencies" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "Disable upstream test applications" FORCE)
# Each configuration has its own prefix, so the archive names remain the same.
set(DISABLE_FORCE_DEBUG_POSTFIX ON CACHE BOOL "Use a configuration-specific prefix" FORCE)

if(NOT IS_DIRECTORY "${TACTIK_FREETYPE_SOURCE}" OR
   NOT IS_DIRECTORY "${TACTIK_HARFBUZZ_SOURCE}")
    message(FATAL_ERROR "Run tools/build-text-stack.py to verify and extract pinned archives.")
endif()
# Normalize the separators before generating CMake install scripts on Windows.
file(TO_CMAKE_PATH "${TACTIK_FREETYPE_SOURCE}" TACTIK_FREETYPE_SOURCE)
file(TO_CMAKE_PATH "${TACTIK_HARFBUZZ_SOURCE}" TACTIK_HARFBUZZ_SOURCE)
if(WIN32)
    add_compile_definitions(WINVER=0x0601 _WIN32_WINNT=0x0601)
endif()

# FreeType uses its own zlib; external PNG/Brotli/BZip2/HarfBuzz/HVF are not needed.
foreach(feature ZLIB BZIP2 PNG HARFBUZZ BROTLI HVF)
    set(FT_DISABLE_${feature} ON CACHE BOOL "Disable optional FreeType dependency" FORCE)
endforeach()
add_subdirectory("${TACTIK_FREETYPE_SOURCE}" freetype)

# HarfBuzz uses the same FreeType; shaping does not require GPU or system text engines.
foreach(feature CAIRO GRAPHITE2 GLIB ICU GOBJECT INTROSPECTION UNISCRIBE GDI DIRECTWRITE)
    set(HB_HAVE_${feature} OFF CACHE BOOL "Disable optional HarfBuzz integration" FORCE)
endforeach()
foreach(feature UTILS SUBSET RASTER VECTOR GPU)
    set(HB_BUILD_${feature} OFF CACHE BOOL "Disable optional HarfBuzz library/tool" FORCE)
endforeach()
set(HB_BUILD_GPU_DEMO OFF CACHE STRING "Disable GPU demo" FORCE)
set(HB_HAVE_FREETYPE ON CACHE BOOL "Use the shared static FreeType target" FORCE)
add_subdirectory("${TACTIK_HARFBUZZ_SOURCE}" harfbuzz)
# Upstream 15.1.0 adds hb-ft.h to install only in the find_package(FreeType) branch.
# With a ready freetype target, the interop itself is compiled, but this public header is omitted.
install(FILES "${TACTIK_HARFBUZZ_SOURCE}/src/hb-ft.h" DESTINATION include/harfbuzz)
