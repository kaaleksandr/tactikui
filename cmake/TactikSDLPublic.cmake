## @file TactikSDLPublic.cmake
## @brief The default public GUI names use the single SDL backend.
include_guard(GLOBAL)
add_library(tactik_ui INTERFACE)
add_library(tactik::ui ALIAS tactik_ui)
target_link_libraries(tactik_ui INTERFACE tactik_sdl_app)
set_target_properties(tactik_ui PROPERTIES EXPORT_NAME ui)

add_library(tactik_ui_cpp INTERFACE)
add_library(tactik::ui_cpp ALIAS tactik_ui_cpp)
target_link_libraries(tactik_ui_cpp INTERFACE tactik_ui)
# The header wrapper requires C++14 on the consumer; the C99 build itself does not require a C++ compiler.
set_target_properties(tactik_ui_cpp PROPERTIES
    EXPORT_NAME ui_cpp INTERFACE_COMPILE_FEATURES cxx_std_14)
