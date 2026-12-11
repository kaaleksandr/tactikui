/** @file tkui_sprite_theme.c @brief Built-in sprite themes and their embedded atlases. */
#include "tactik/tui.h"
#include "tkui_classic_sprite_regions.h"
#include "tkui_sample_sprite_regions.h"
#include "tkui_sprite_atlases.h"

/**
 * @brief Describes the built-in Sample atlas and its region map.
 * @return Descriptor with immutable PNG bytes and regions borrowed for the program lifetime.
 */
tkui_sprite_theme tkui_sprite_theme_sample(void)
{
    const tkui_sprite_theme theme = { tkui_sprite_theme_atlas,
                                      sizeof(tkui_sprite_theme_atlas),
                                      tkui_sample_sprite_regions,
                                      sizeof(tkui_sample_sprite_regions) /
                                          sizeof(tkui_sample_sprite_regions[0]),
                                      tkui_sample_sprite_dpi };
    return theme;
}

/**
 * @brief Describes the built-in Classic atlas and its shared region map.
 * @param dark Nonzero selects the dark PNG; zero selects the light PNG.
 * @return Descriptor with immutable PNG bytes and regions borrowed for the program lifetime.
 */
tkui_sprite_theme tkui_sprite_theme_classic(int dark)
{
    const tkui_sprite_theme theme = {
        dark ? tkui_classic_sprite_dark : tkui_classic_sprite_light,
        dark ? sizeof(tkui_classic_sprite_dark) : sizeof(tkui_classic_sprite_light),
        tkui_classic_sprite_regions,
        sizeof(tkui_classic_sprite_regions) / sizeof(tkui_classic_sprite_regions[0]),
        tkui_classic_sprite_dpi
    };
    return theme;
}
