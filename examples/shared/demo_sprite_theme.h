/** @file demo_sprite_theme.h @brief Caption styles for the galleries' atlas previews. */
#ifndef TACTIK_DEMO_SPRITE_THEME_H
#define TACTIK_DEMO_SPRITE_THEME_H

#include "tactik/tui.h"
#include <string.h>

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
