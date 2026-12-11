## @file TactikEmbedBytes.cmake
## @brief Generates C byte initializers from binary assets.
include_guard(GLOBAL)

## @brief Reads an asset and formats its bytes for a C array initializer.
## @param source Absolute source asset path, tracked as a configure dependency.
## @param result Name of the CMake variable receiving the formatted bytes.
## @return No return value. An unreadable asset stops configuration.
function(tactik_embed_bytes source result)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(READ "${source}" asset_hex HEX)
    string(REGEX REPLACE "(..)" "0x\\1, " asset_bytes "${asset_hex}")
    string(REPEAT "0x[0-9a-f][0-9a-f], " 12 asset_row_pattern)
    string(REGEX REPLACE "(${asset_row_pattern})" "\\1\n" asset_bytes "${asset_bytes}")
    string(REPLACE " \n" "\n" asset_bytes "${asset_bytes}")
    string(STRIP "${asset_bytes}" asset_bytes)
    string(REPLACE "\n" "\n    " asset_bytes "${asset_bytes}")
    set(${result} "${asset_bytes}" PARENT_SCOPE)
endfunction()
