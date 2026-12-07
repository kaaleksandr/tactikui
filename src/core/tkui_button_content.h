/** @file tkui_button_content.h @brief The overall geometry of the image group and the button caption. */
#ifndef TACTIK_CORE_TKUI_BUTTON_CONTENT_H
#define TACTIK_CORE_TKUI_BUTTON_CONTENT_H
#include "tkui_widget_state.h"
#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Borrowing metrics and settings are already translated backend to physical pixels. */
typedef struct tkui_button_content_input
{
    tkui_core_rect bounds;
    int padding;
    /* Full string metrics; text_height=0 means no caption. */
    int text_width, text_height;
    /* The desired image size; 0.0 means no image. */
    int image_width, image_height, gap;
    tkui_button_image_placement placement;
    tkui_text_align alignment;
} tkui_button_content_input;

/** @brief Semi-open physical areas; image/text can be empty, clip limits the group. */
typedef struct tkui_button_content_placement
{
    tkui_core_rect clip, image, text;
} tkui_button_content_placement;

/** @brief Non-intersecting caption and menu arrows in the physical coordinates of the window. */
typedef struct tkui_button_parts
{
    tkui_core_rect primary, menu;
} tkui_button_parts;

/**
 * @brief Separates the right menu area, limiting it to the actual button width.
 * @param bounds Borrowed semi-open rect; width/height from 0 to INT_MAX, not NULL.
 * @param menu_width The non-negative desired width of the arrow in physical pixels.
 * @param result Required output; bounds can be inside it, error saves the output.
 * @return 1 for success, including empty primary/menu; 0 for incorrect input/overflow.
 */
int tkui_core_button_parts_layout(const tkui_core_rect *bounds,
                                  int menu_width,
                                  tkui_button_parts *result);

/**
 * @brief Places the image and single-line caption with the previous rounding of the Windows renderer.
 * @param input Borrowing allowed bounds and non-negative sizes int; not NULL. Width/height
 * bounds do not exceed INT_MAX; padding is reduced to preserve font height.
 * @param result Mandatory non-intersecting output; preserved in case of error/overflow.
 * @return 1 for success, including empty clip; 0 for invalid arguments or out of int32_t.
 * @note The image is reduced with proportions, the text gets the remainder with space for ellipsis.
 */
int tkui_core_button_content_layout(const tkui_button_content_input *input,
                                    tkui_button_content_placement *result);
#ifdef __cplusplus
}
#endif
#endif
