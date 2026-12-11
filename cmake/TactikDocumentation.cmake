## @file TactikDocumentation.cmake
## @brief Installs the guides with links adapted to the SDK directory layout.

get_filename_component(tactik_doc_source "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(tactik_doc_build "${CMAKE_CURRENT_BINARY_DIR}/sdk-docs")
file(GLOB_RECURSE tactik_docs CONFIGURE_DEPENDS RELATIVE "${tactik_doc_source}"
    "${tactik_doc_source}/docs/*.md"
    "${tactik_doc_source}/examples/*.md"
    "${tactik_doc_source}/third_party/*/README.md")
list(APPEND tactik_docs README.md ARCHITECTURE.md AGENTS.md CHANGELOG.md)

foreach(document IN LISTS tactik_docs)
    set(source "${tactik_doc_source}/${document}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(READ "${source}" content)
    get_filename_component(directory "${document}" DIRECTORY)

    # Keep external and documentation links as written. Headers move to the SDK include directory,
    # and references to checkout-only files keep the path without pointing at a missing file.
    string(REGEX MATCHALL "\\[[^][\r\n]+\\]\\([^() \t\r\n]+\\)" links "${content}")
    foreach(link IN LISTS links)
        if(NOT link MATCHES "^\\[([^]]+)\\]\\(([^)#]+)(#[^)]*)?\\)$")
            continue()
        endif()
        set(label "${CMAKE_MATCH_1}")
        set(target "${CMAKE_MATCH_2}")
        set(anchor "${CMAKE_MATCH_3}")
        if(target MATCHES "^[A-Za-z][A-Za-z0-9+.-]*:")
            continue()
        endif()
        get_filename_component(target_absolute "${tactik_doc_source}/${directory}/${target}" ABSOLUTE)
        file(RELATIVE_PATH repository_path "${tactik_doc_source}" "${target_absolute}")
        if(repository_path MATCHES "^include/(.+)$")
            file(RELATIVE_PATH installed_path
                "${CMAKE_INSTALL_FULL_DOCDIR}/${directory}"
                "${CMAKE_INSTALL_FULL_INCLUDEDIR}/${CMAKE_MATCH_1}")
            string(REPLACE "${link}" "[${label}](${installed_path}${anchor})" content "${content}")
        elseif(repository_path MATCHES "^(src|tests|tools|cmake|[.]github)(/|$)" OR
               repository_path STREQUAL "CMakeLists.txt")
            string(REPLACE "${link}" "${label} (`${repository_path}` in the source checkout)"
                content "${content}")
        endif()
    endforeach()

    if(document STREQUAL "README.md")
        string(REGEX REPLACE "^# Tactik UI\n" "# Tactik UI\n\nSee the [installed SDK guide](docs/sdk.md) to build against this installation. The source build instructions below apply to a checkout.\n"
            content "${content}")
    elseif(document MATCHES "^examples/[^/]+/readme[.]md$")
        string(REGEX REPLACE "^(#[^\n]+\n)" "\\1\nSee [Build examples against the SDK](../../docs/sdk.md#build-examples-against-the-sdk) for installed packages. The scripts described below run from a source checkout.\n"
            content "${content}")
    endif()

    file(WRITE "${tactik_doc_build}/${document}.in" "${content}")
    configure_file("${tactik_doc_build}/${document}.in" "${tactik_doc_build}/${document}" COPYONLY)
    install(FILES "${tactik_doc_build}/${document}" DESTINATION "${CMAKE_INSTALL_DOCDIR}/${directory}")
endforeach()

install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DOCDIR}")
install(FILES third_party/stb/README.txt DESTINATION "${CMAKE_INSTALL_DOCDIR}/third_party/stb")
install(DIRECTORY docs/media/ DESTINATION "${CMAKE_INSTALL_DOCDIR}/docs/media")
install(DIRECTORY assets/sprites/ DESTINATION "${CMAKE_INSTALL_DOCDIR}/assets/sprites")
install(DIRECTORY examples/ DESTINATION "${CMAKE_INSTALL_DOCDIR}/examples"
    PATTERN "*.md" EXCLUDE PATTERN "build.cmd" EXCLUDE PATTERN "build.sh" EXCLUDE
    PATTERN "CMakeLists.txt" EXCLUDE PATTERN "standalone.cmake" EXCLUDE)
if(TACTIK_INSTALL_SDL)
    install(FILES examples/CMakeLists.txt DESTINATION "${CMAKE_INSTALL_DOCDIR}/examples")
    install(FILES cmake/TactikCompileOptions.cmake cmake/TactikDemoAssets.cmake
        cmake/TactikEmbedBytes.cmake
        cmake/TactikGUIExecutable.cmake cmake/TactikSDLExamples.cmake
        DESTINATION "${CMAKE_INSTALL_DOCDIR}/cmake")
endif()
