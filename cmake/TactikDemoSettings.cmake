## @file TactikDemoSettings.cmake
## @brief C99 configuration repository for C gallery and format compatibility checks.
include_guard(GLOBAL)
get_filename_component(demo_settings_directory
    "${CMAKE_CURRENT_LIST_DIR}/../examples/gallery_c" ABSOLUTE)
if(TACTIK_EXAMPLE_TARGET STREQUAL "demo_c" AND TACTIK_EXAMPLE_DIRECTORY)
    set(demo_settings_directory "${TACTIK_EXAMPLE_DIRECTORY}")
endif()
add_library(tactik_demo_settings STATIC "${demo_settings_directory}/demo_settings.c")
target_include_directories(tactik_demo_settings PUBLIC "${demo_settings_directory}")
target_link_libraries(tactik_demo_settings PUBLIC tactik_core)
target_compile_features(tactik_demo_settings PUBLIC c_std_99)
tactik_compile_options(tactik_demo_settings)
