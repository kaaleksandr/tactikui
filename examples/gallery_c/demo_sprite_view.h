/** @file demo_sprite_view.h @brief C99 gallery page for sprite themes. */
#ifndef TACTIK_DEMO_SPRITE_VIEW_H
#define TACTIK_DEMO_SPRITE_VIEW_H

#include "../shared/demo_sprite_theme.h"

/**
 * @brief Applies the selected skin and sizes its atlas preview.
 * @param view Borrowed gallery state with a built sprite page.
 * @param skin Component skin to apply.
 * @return No return value. Records errors in the gallery state.
 */
static void demo_configure_sprite_theme(demo_view *view, demo_sprite_skin skin)
{
    const tkui_theme palette = tkui_app_theme(view->app);
    const int classic = skin == DEMO_SPRITE_CLASSIC;
    const int dark = classic && tkui_color_contrast(palette.background, 0xFFFFFF) >
                                    tkui_color_contrast(palette.background, 0);
    tkui_sprite_theme theme;
    tkui_status status;
    int index;

    if (skin == view->sprite_skin && dark == view->sprite_dark)
    {
        return;
    }
    theme = classic ? tkui_sprite_theme_classic(dark) : tkui_sprite_theme_sample();
    status = tkui_app_set_sprite_theme(view->app, skin == DEMO_SPRITE_DEFAULT ? NULL : &theme);
    demo_remember_status(view, status);
    if (status != TKUI_OK)
    {
        demo_remember_status(
            view, tkui_combo_box_set_current_index(view->sprite_selector, view->sprite_skin));
        return;
    }
    if (classic != (view->sprite_skin == DEMO_SPRITE_CLASSIC) || dark != view->sprite_dark)
    {
        demo_remember_status(
            view, tkui_picture_box_load_memory(view->sprite_atlas, theme.atlas, theme.atlas_size));
        demo_remember_status(
            view,
            tkui_picture_box_set_size_mode(view->sprite_atlas,
                                           classic ? TKUI_PICTURE_ZOOM : TKUI_PICTURE_CENTER));
    }
    view->sprite_skin = skin;
    view->sprite_dark = dark;
    for (index = 0; index < 3; ++index)
    {
        const tkui_style style =
            demo_sprite_caption_style(skin == DEMO_SPRITE_SAMPLE, index == 0 ? 2 : 6);
        demo_remember_status(view, tkui_set_style(view->sprite_buttons[index], &style));
    }
}

/**
 * @brief Applies the skin when the user changes the selection.
 * @param event Borrowed event from the skin selector.
 * @param context Borrowed non-null gallery state.
 * @return No return value.
 */
static void demo_sprite_select_event(tkui_event_utf8 *event, void *context)
{
    if (event->type == TKUI_CHANGE)
    {
        const int index = tkui_combo_box_get_current_index(event->source);
        if (index >= DEMO_SPRITE_DEFAULT && index <= DEMO_SPRITE_CLASSIC)
        {
            demo_configure_sprite_theme((demo_view *)context, (demo_sprite_skin)index);
        }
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
 * @brief Creates a native-size sample atlas preview and controls to demonstrate the selected skin.
 * @param view Borrowed gallery state, which records initialization errors.
 * @param page Borrowed scroll view that owns the created controls.
 * @return No return value.
 */
static void demo_build_sprite_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *row;
    tkui_widget *widget;
    tkui_widget *progress;
    tkui_widget *slider;
    const tkui_style compact_style = demo_sprite_caption_style(0, 2);
    const tkui_sprite_theme sample_theme = tkui_sprite_theme_sample();

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 36, 0, 8);
    demo_label_utf8(view, row, "Component skin", 116, TKUI_FILL);
    view->sprite_selector = demo_layout(view, tkui_combo_box(row), TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(view,
                         tkui_combo_box_add_item_utf8(view->sprite_selector, "Default", NULL));
    demo_remember_status(
        view, tkui_combo_box_add_item_utf8(view->sprite_selector, "Sample sprites", NULL));
    demo_remember_status(
        view, tkui_combo_box_add_item_utf8(view->sprite_selector, "Classic sprites", NULL));
    demo_remember_status(
        view, tkui_combo_box_set_current_index(view->sprite_selector, DEMO_SPRITE_DEFAULT));
    demo_remember_status(
        view, tkui_on_event_utf8(view->sprite_selector, demo_sprite_select_event, view, NULL));

    demo_heading_utf8(view, page, "Sprite atlas", 22, 32);
    view->sprite_atlas = demo_layout(view, tkui_picture_box(page), TKUI_FILL, 96, 0, 0);
    demo_remember_status(view,
                         tkui_picture_box_set_size_mode(view->sprite_atlas, TKUI_PICTURE_CENTER));
    demo_remember_status(view,
                         tkui_picture_box_load_memory(
                             view->sprite_atlas, sample_theme.atlas, sample_theme.atlas_size));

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
    widget = demo_layout(view, tkui_repeat_button_utf8(row, "Disabled"), 176, 36, 0, 0);
    tkui_set_enabled(widget, 0);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 58, 0, 8);
    widget =
        demo_layout(view, tkui_checkbox_utf8(row, "Checked option"), TKUI_FILL, TKUI_FILL, 0, 0);
    tkui_set_checked(widget, 1);
    widget = demo_layout(
        view, tkui_radio_button_utf8(row, "Selected option"), TKUI_FILL, TKUI_FILL, 0, 0);
    tkui_set_checked(widget, 1);
    widget = demo_layout(
        view, tkui_toggle_switch_utf8(row, "Toggle switch"), TKUI_FILL, TKUI_FILL, 0, 0);
    tkui_set_checked(widget, 1);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 34, 0, 8);
    demo_layout(view, tkui_edit_line_utf8(row, "Editable text"), TKUI_FILL, 34, 0, 0);
    widget = demo_layout(view, tkui_combo_box(row), TKUI_FILL, 34, 0, 0);
    demo_remember_status(view, tkui_combo_box_add_item_utf8(widget, "Standard", NULL));
    demo_remember_status(view, tkui_combo_box_add_item_utf8(widget, "Compact", NULL));
    demo_remember_status(view, tkui_combo_box_set_current_index(widget, 0));
    demo_layout(view, tkui_number_box(row, 42), 96, 34, 0, 0);

    demo_heading_utf8(view, page, "Progress", 20, 28);
    slider = demo_layout(view, tkui_slider(page, 62), TKUI_FILL, 28, 0, 0);
    progress = demo_layout(view, tkui_progress_bar(page, 62), TKUI_FILL, 18, 0, 0);
    demo_remember_status(view,
                         tkui_on_event_utf8(slider, demo_sprite_progress_event, progress, NULL));
}

#endif
