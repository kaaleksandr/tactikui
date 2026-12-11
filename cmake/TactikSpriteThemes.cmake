## @file TactikSpriteThemes.cmake
## @brief Embeds the built-in sprite themes into the core library.
include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/TactikEmbedBytes.cmake")

## @brief Generates declarations for a built-in sprite theme from its text map.
## @param source Absolute source map path. Its widget, part and state names match C enum names.
## @param name C identifier prefix of the theme.
## @param destination Absolute generated header path, replaced only when its contents change.
## @return No return value. Invalid map structure stops CMake configuration.
function(tactik_embed_sprite_map source name destination)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(STRINGS "${source}" lines ENCODING UTF-8)
    list(POP_FRONT lines version)
    if(NOT version STREQUAL "TactikUI Sprites 1")
        message(FATAL_ERROR "Unsupported sprite map version in ${source}")
    endif()

    set(dpi 96)
    set(regions "")
    foreach(line IN LISTS lines)
        string(STRIP "${line}" line)
        if(line STREQUAL "" OR line MATCHES "^#")
            continue()
        endif()
        if(line MATCHES "^dpi[ \t]+([1-9][0-9]*)$")
            set(dpi "${CMAKE_MATCH_1}")
            continue()
        endif()

        separate_arguments(fields UNIX_COMMAND "${line}")
        list(LENGTH fields field_count)
        if(NOT field_count EQUAL 11)
            message(FATAL_ERROR "Invalid sprite region in ${source}: ${line}")
        endif()
        list(POP_FRONT fields kind part state)
        string(TOUPPER "${kind}" kind)
        string(TOUPPER "${part}" part)
        string(TOUPPER "${state}" state)
        string(REPLACE "+" " | TKUI_SPRITE_" state "${state}")
        list(POP_FRONT fields x y width height)
        list(JOIN fields ", " insets)
        string(APPEND regions "    { TKUI_${kind}, TKUI_SPRITE_${part}, TKUI_SPRITE_${state}, "
            "{ ${x}, ${y}, ${width}, ${height} }, ${insets} },\n")
    endforeach()
    if(regions STREQUAL "")
        message(FATAL_ERROR "No sprite regions in ${source}")
    endif()

    string(CONCAT declarations
        "/** @file ${name}_regions.h @brief Regions generated from the sprite map. */\n"
        "/** @brief Source atlas density in dots per inch. */\n"
        "enum { ${name}_dpi = ${dpi} };\n\n"
        "/** @brief Immutable source regions in atlas pixels. */\n"
        "static const tkui_sprite_region ${name}_regions[] =\n{\n${regions}};\n")
    file(CONFIGURE OUTPUT "${destination}" CONTENT "${declarations}" @ONLY)
endfunction()

set(tactik_sprite_source "${TACTIK_CORE_ROOT}/assets/sprites")
set(tactik_sprite_generated "${CMAKE_CURRENT_BINARY_DIR}/generated/sprite-themes")
tactik_embed_sprite_map("${tactik_sprite_source}/sprite_theme_atlas.tksprites"
    tkui_sample_sprite "${tactik_sprite_generated}/tkui_sample_sprite_regions.h")
tactik_embed_sprite_map("${tactik_sprite_source}/classic_sprite_theme.tksprites"
    tkui_classic_sprite "${tactik_sprite_generated}/tkui_classic_sprite_regions.h")

set(sprite_atlas_code "/** @file tkui_sprite_atlases.h @brief Built-in encoded PNG atlases. */\n")
foreach(atlas IN ITEMS sprite_theme_atlas classic_sprite_light classic_sprite_dark)
    tactik_embed_bytes("${tactik_sprite_source}/${atlas}.png" atlas_bytes)
    string(APPEND sprite_atlas_code
        "\n/** @brief Encoded PNG bytes for ${atlas}. */\n"
        "static const unsigned char tkui_${atlas}[] =\n{\n    ${atlas_bytes}\n};\n")
endforeach()
file(CONFIGURE OUTPUT "${tactik_sprite_generated}/tkui_sprite_atlases.h"
    CONTENT "${sprite_atlas_code}" @ONLY)
