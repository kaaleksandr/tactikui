## @file TactikVersion.cmake
## @brief Resolves the SDK version for release builds, Git checkouts and source archives.
include_guard(GLOBAL)

# Archive refs: $Format:%D$

## @brief Read the release tag supplied by CI, the nearest reachable tag or the archive tag.
## @param output Name of the caller's variable to receive the three-component version string.
## @return Sets the output to 0.0.0 when no tag is available. An invalid override is fatal.
function(tactik_get_project_version output)
    set(number "(0|[1-9][0-9]*)")
    set(version_pattern "${number}[.]${number}[.]${number}")
    if(NOT DEFINED TACTIK_RELEASE_TAG AND NOT "$ENV{TACTIK_RELEASE_TAG}" STREQUAL "")
        set(TACTIK_RELEASE_TAG "$ENV{TACTIK_RELEASE_TAG}")
    endif()
    if(DEFINED TACTIK_RELEASE_TAG)
        if(NOT "${TACTIK_RELEASE_TAG}" MATCHES "^v(${version_pattern})$")
            message(FATAL_ERROR "TACTIK_RELEASE_TAG must be vMAJOR.MINOR.PATCH with no leading zeros.")
        endif()
        set(${output} "${CMAKE_MATCH_1}" PARENT_SCOPE)
        return()
    endif()

    get_filename_component(source_root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
    # A vendored copy without its own .git must not inherit the enclosing project's version.
    if(EXISTS "${source_root}/.git")
        find_package(Git QUIET)
        if(Git_FOUND)
            set(git "${GIT_EXECUTABLE}" -C "${source_root}" "--git-dir=${source_root}/.git")
            # Git uses globs. Exclude suffixes, extra fields and noncanonical zero-prefixed fields
            # so an unrelated tag on HEAD cannot hide a valid release earlier in the history.
            execute_process(COMMAND ${git} describe --tags --abbrev=0
                --match "v[0-9]*.[0-9]*.[0-9]*" --exclude "v*[!0-9.]*" --exclude "v*.*.*.*"
                --exclude "v0[0-9]*" --exclude "v*.0[0-9]*" HEAD
                OUTPUT_VARIABLE tag OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)

            if(NOT CMAKE_SCRIPT_MODE_FILE)
                # HEAD may belong to a linked worktree while tags and branch tips are shared.
                execute_process(COMMAND ${git} rev-parse
                    --absolute-git-dir --git-common-dir RESULT_VARIABLE result
                    OUTPUT_VARIABLE directories OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
                if(result EQUAL 0)
                    string(REPLACE "\n" ";" directories "${directories}")
                    list(GET directories 0 git_dir)
                    list(GET directories 1 common_dir)
                    get_filename_component(common_dir "${common_dir}" ABSOLUTE BASE_DIR "${source_root}")
                    file(STRINGS "${git_dir}/HEAD" head LIMIT_COUNT 1)
                    set(refs "${common_dir}/packed-refs" "${common_dir}/refs/tags/v[0-9]*"
                        "${common_dir}/reftable/tables.list" "${git_dir}/reftable/tables.list")
                    if(head MATCHES "^ref: (refs/heads/.+)$")
                        list(APPEND refs "${common_dir}/${CMAKE_MATCH_1}")
                    endif()
                    file(GLOB ref_files LIST_DIRECTORIES false CONFIGURE_DEPENDS ${refs})
                    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                        "${git_dir}/HEAD" ${ref_files})
                endif()
            endif()
            if(tag MATCHES "^v(${version_pattern})$")
                set(${output} "${CMAKE_MATCH_1}" PARENT_SCOPE)
                return()
            endif()
        endif()
    endif()

    # Git archive substitutes refs into a comment. Read the text as data, including branch names.
    file(STRINGS "${CMAKE_CURRENT_FUNCTION_LIST_FILE}" refs REGEX "^# Archive refs: " LIMIT_COUNT 1)
    if(refs MATCHES "(^# Archive refs: |, )tag: v(${version_pattern})(, |$)")
        set(${output} "${CMAKE_MATCH_2}" PARENT_SCOPE)
    else()
        set(${output} "0.0.0" PARENT_SCOPE)
    endif()
endfunction()
