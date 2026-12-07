## @file TactikSDLInstall.cmake
## @brief Installs the full SDL component separately from the headless core.
include_guard(GLOBAL)

set(tactik_sdl_install_targets
    tactik_sdl_app tactik_sdl_platform tactik_text tactik_sdl_editor tactik_sdl_label)
# Standard GUI names are exported along with SDL, leaving the core independent.
list(APPEND tactik_sdl_install_targets tactik_ui tactik_ui_cpp)
set(TACTIK_PACKAGE_FONTCONFIG OFF)
if(TARGET tactik_font_locator)
    list(APPEND tactik_sdl_install_targets tactik_font_locator tactik_system_text)
    if(NOT WIN32)
        set(TACTIK_PACKAGE_FONTCONFIG ON)
    endif()
endif()
set(TACTIK_PACKAGE_X11 OFF)
set(TACTIK_PACKAGE_GIO OFF)
if(TACTIK_BUILD_GSETTINGS AND TARGET PkgConfig::TACTIK_GIO)
    set(TACTIK_PACKAGE_GIO ON)
endif()
if(TACTIK_BUILD_X11_POINTER_TARGET AND TARGET PkgConfig::TACTIK_X11_DRAG)
    set(TACTIK_PACKAGE_X11 ON)
endif()
foreach(target IN LISTS tactik_sdl_install_targets)
    # The build-tree and the installed package use the same tactik::* names.
    string(REGEX REPLACE "^tactik_" "" exported "${target}")
    set_target_properties(${target} PROPERTIES EXPORT_NAME "${exported}")
endforeach()
# Publish geometry and unchangeable text layouts for external editor renderer.
install(FILES
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/tkui_code_view.h"
    "${CMAKE_CURRENT_LIST_DIR}/../src/platform/tkui_text.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/tactik/platform")
install(TARGETS ${tactik_sdl_install_targets} EXPORT TactikSDLTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(EXPORT TactikSDLTargets FILE TactikSDLTargets.cmake NAMESPACE tactik::
    DESTINATION "${tactik_package_directory}")

if(TACTIK_TEXT_PROVIDER STREQUAL "PREFIX")
    # The confirmed manifest archives are ported together with the licenses, without the original build paths.
    foreach(dependency IN ITEMS freetype harfbuzz fribidi)
        get_target_property(archive "tactik_text_${dependency}" IMPORTED_LOCATION)
        install(FILES "${archive}" DESTINATION "${CMAKE_INSTALL_LIBDIR}/tactik/text")
    endforeach()
    install(DIRECTORY "${TACTIK_TEXT_PREFIX}/share/licenses/tactik-text"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/licenses")
    install(FILES "${TACTIK_TEXT_PREFIX}/share/tactik/text-stack.json"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/tactik")
endif()
if(TARGET tactik_accesskit)
    get_filename_component(tactik_accesskit_filename "${tactik_accesskit_library}" NAME)
    install(FILES "${tactik_accesskit_library}" DESTINATION "${CMAKE_INSTALL_LIBDIR}/tactik/accesskit")
    install(FILES "${tactik_accesskit_SOURCE_DIR}/LICENSE-APACHE" "${tactik_accesskit_SOURCE_DIR}/LICENSE-MIT"
        "${tactik_accesskit_SOURCE_DIR}/LICENSE.chromium" "${tactik_accesskit_SOURCE_DIR}/AUTHORS"
        DESTINATION "${CMAKE_INSTALL_DATAROOTDIR}/licenses/accesskit")
endif()
configure_file("${CMAKE_CURRENT_LIST_DIR}/TactikSDLDependencies.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/TactikSDLDependencies.cmake" @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/TactikSDLDependencies.cmake"
    DESTINATION "${tactik_package_directory}")
