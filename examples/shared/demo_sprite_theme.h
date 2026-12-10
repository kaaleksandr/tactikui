/** @file demo_sprite_theme.h @brief Atlas regions shared by the C99 and C++14 galleries. */
#ifndef TACTIK_DEMO_SPRITE_THEME_H
#define TACTIK_DEMO_SPRITE_THEME_H

#include "demo_assets.h"
#include "tactik/tui.h"
#include "demo_classic_sprite_regions.h"
#include <string.h>

/**
 * @brief Describes the embedded 96-DPI sample atlas.
 * @return Theme whose borrowed PNG and region table remain valid for the program lifetime.
 */
static tkui_sprite_theme demo_sprite_theme(void)
{
    static const tkui_sprite_region regions[] = {
        { TKUI_REPEAT_BUTTON, TKUI_SPRITE_BODY, TKUI_SPRITE_NORMAL, { 0, 0, 16, 16 }, 5, 5, 5, 5 },
        { TKUI_REPEAT_BUTTON, TKUI_SPRITE_BODY, TKUI_SPRITE_HOVER, { 16, 0, 16, 16 }, 5, 5, 5, 5 },
        { TKUI_REPEAT_BUTTON,
          TKUI_SPRITE_BODY,
          TKUI_SPRITE_PRESSED,
          { 32, 0, 16, 16 },
          5,
          5,
          5,
          5 },
        { TKUI_REPEAT_BUTTON,
          TKUI_SPRITE_BODY,
          TKUI_SPRITE_DISABLED,
          { 64, 0, 16, 16 },
          5,
          5,
          5,
          5 },
        { TKUI_TOGGLE_BUTTON, TKUI_SPRITE_BODY, TKUI_SPRITE_NORMAL, { 0, 0, 16, 16 }, 5, 5, 5, 5 },
        { TKUI_TOGGLE_BUTTON,
          TKUI_SPRITE_BODY,
          TKUI_SPRITE_CHECKED,
          { 48, 0, 16, 16 },
          5,
          5,
          5,
          5 },
        { TKUI_PROGRESS_BAR, TKUI_SPRITE_TRACK, TKUI_SPRITE_NORMAL, { 80, 0, 16, 16 }, 5, 5, 5, 5 },
        { TKUI_PROGRESS_BAR, TKUI_SPRITE_FILL, TKUI_SPRITE_NORMAL, { 96, 0, 16, 16 }, 5, 5, 5, 5 }
    };
    tkui_sprite_theme theme = { demo_sprite_atlas_bytes,
                                demo_sprite_atlas_size,
                                regions,
                                sizeof(regions) / sizeof(regions[0]),
                                96 };
    return theme;
}

/**
 * @brief Describes the Classic sprite atlas for the selected appearance.
 * @param dark Nonzero selects the dark PNG, zero selects the light PNG.
 * @return Theme whose borrowed PNG and shared region table remain valid for the program lifetime.
 */
static tkui_sprite_theme demo_classic_sprite_theme(int dark)
{
    tkui_sprite_theme theme = {
        dark ? demo_classic_sprite_dark_bytes : demo_classic_sprite_light_bytes,
        dark ? demo_classic_sprite_dark_size : demo_classic_sprite_light_size,
        demo_classic_sprite_regions,
        sizeof(demo_classic_sprite_regions) / sizeof(demo_classic_sprite_regions[0]),
        DEMO_CLASSIC_SPRITE_DPI
    };
    return theme;
}

/**
 * @brief Defines caption colors and padding for the atlas preview buttons.
 * @param enabled Nonzero uses a foreground that contrasts with the atlas.
 * @param padding Button padding in DIP.
 * @return Style by value, with dimensions in DIP and default theme fonts.
 */
static tkui_style demo_sprite_caption_style(int enabled, int padding)
{
    tkui_style style;
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_PADDING;
    style.padding = padding;
    if (enabled)
    {
        style.override_mask |= TKUI_STYLE_TEXT;
        style.text = 0xF7FCFB;
    }

    return style;
}

#endif
