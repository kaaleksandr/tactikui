/** @file demo_sprite_view.h @brief C99 gallery page for sprite themes. */
#ifndef TACTIK_DEMO_SPRITE_VIEW_H
#define TACTIK_DEMO_SPRITE_VIEW_H

#include "../shared/demo_sprite_theme.h"

/**
 * @brief Applies the embedded atlas or restores the current code theme's component surfaces.
 * @param view Borrowed gallery state with a built sprite page.
 * @param enabled Nonzero enables the atlas.
 * @return No return value. Records errors in the gallery state.
 */
static void demo_configure_sprite_theme(demo_view *view, int enabled)
{
    const tkui_sprite_theme theme = demo_sprite_theme();
    const tkui_status status = tkui_app_set_sprite_theme(view->app, enabled ? &theme : NULL);
    int index;

    demo_remember_status(view, status);
    if (status != TKUI_OK)
    {
        tkui_set_checked(view->sprite_toggle, !enabled);
        return;
    }
    tkui_set_checked(view->sprite_toggle, enabled);
    for (index = 0; index < 3; ++index)
    {
        const tkui_style style = demo_sprite_caption_style(enabled, index == 0 ? 2 : 6);
        demo_remember_status(view, tkui_set_style(view->sprite_buttons[index], &style));
    }
}

/**
 * @brief Applies the atlas when the user changes the theme switch.
 * @param event Borrowed event from the sprite theme switch.
 * @param context Borrowed non-null gallery state.
 * @return No return value.
 */
static void demo_sprite_switch_event(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        demo_configure_sprite_theme((demo_view *)context, event->value);
    }
}

/**
 * @brief Copies the slider value into the skinned progress bar.
 * @param event Borrowed event from the range slider.
 * @param context Borrowed live progress bar.
 * @return No return value.
 */
static void demo_sprite_progress_event(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        tkui_set_value((tkui_widget *)context, event->value);
    }
}

/**
 * @brief Creates a sprite atlas preview and a set of controls that use it.
 * @param view Borrowed gallery state, which records initialization errors.
 * @param page Borrowed scroll view that owns the created controls.
 * @return No return value.
 */
static void demo_build_sprite_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *atlas;
    tkui_widget *row;
    tkui_widget *disabled;
    tkui_widget *progress;
    tkui_widget *slider;
    const tkui_style compact_style = demo_sprite_caption_style(0, 2);

    view->sprite_toggle =
        demo_layout(view, tkui_toggle_switch_utf8(page, "Use sprite theme"), TKUI_FILL, 58, 0, 0);
    demo_remember_status(
        view, tkui_on_event_utf8(view->sprite_toggle, demo_sprite_switch_event, view, NULL));

    demo_heading_utf8(view, page, "Sprite atlas", 22, 32);
    atlas = demo_layout(view, tkui_picture_box(page), TKUI_FILL, 96, 0, 0);
    demo_remember_status(view, tkui_picture_box_set_size_mode(atlas, TKUI_PICTURE_ZOOM));
    demo_remember_status(
        view, tkui_picture_box_load_memory(atlas, demo_sprite_atlas_bytes, demo_sprite_atlas_size));
    demo_label_utf8(
        view, page, "Normal / Hover / Pressed / Checked / Disabled / Track / Fill", TKUI_FILL, 26);

    demo_heading_utf8(view, page, "Components", 22, 32);
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 42, 0, 8);
    view->sprite_buttons[0] =
        demo_layout(view, tkui_repeat_button_utf8(row, "Preview typography"), 176, 24, 0, 0);
    view->sprite_buttons[1] =
        demo_layout(view, tkui_repeat_button_utf8(row, "Preview typography"), TKUI_FILL, 42, 0, 0);
    demo_remember_status(view, tkui_set_style(view->sprite_buttons[0], &compact_style));

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 42, 0, 8);
    view->sprite_buttons[2] =
        demo_layout(view, tkui_toggle_button_utf8(row, "Checked"), 176, 36, 0, 0);
    tkui_set_checked(view->sprite_buttons[2], 1);
    disabled = demo_layout(view, tkui_repeat_button_utf8(row, "Disabled"), 176, 36, 0, 0);
    tkui_set_enabled(disabled, 0);

    demo_heading_utf8(view, page, "Progress", 20, 28);
    slider = demo_layout(view, tkui_slider(page, 62), TKUI_FILL, 28, 0, 0);
    progress = demo_layout(view, tkui_progress_bar(page, 62), TKUI_FILL, 18, 0, 0);
    demo_remember_status(view,
                         tkui_on_event_utf8(slider, demo_sprite_progress_event, progress, NULL));
}

#endif
