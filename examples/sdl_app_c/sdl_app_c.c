/** @file sdl_app_c.c @brief Public UTF-8 SDL example C99 with normal CRT main. */
#include "../shared/sdl_app_scene.h"
#include "../shared/sdl_app_options.h"
#ifdef TACTIK_EXAMPLE_SMOKE
#include "sdl_app_smoke.h"
#endif
#include "../shared/sdl_app_icon.h"

/**
 * @brief Creates a scene with blue accent, shape and async dialog, launches a smoke or loop.
 * @param argc Number of CRT arguments; not less than 1.
 * @param argv Borrowing CRT arguments; without parameters works interactively.
 * @return 0 after normal closure/successful smoke, otherwise 1; all resources are released.
 */
int main(int argc, char **argv)
{
    sdl_app_scene scene = { 0 };
#ifdef TACTIK_EXAMPLE_SMOKE
    sdl_app_smoke smoke;
#endif
    tkui_window *window;
    tkui_widget *root, *form, *name, *password, *footer, *toggle, *choice, *repeat, *link, *bar;
    tkui_widget *menu_row, *dropdown, *split, *toggle_split;
    tkui_widget *choices_row, *check, *first_radio, *second_radio, *toggle_switch;
    tkui_widget *progress_row, *progress, *busy, *ring, *spinner;
    tkui_widget *slider_row, *slider, *delayed_slider;
    tkui_widget *picture_row, *zoom, *fill, *animated, *rating;
    tkui_widget *list_row, *list, *box;
    int mode = sdl_app_example_mode(argc, argv), result = 1;
#ifndef TACTIK_EXAMPLE_SMOKE
    if (mode > 0)
    {
        fprintf(stderr, "Smoke mode requires BUILD_TESTING=ON\n");
        return 1;
    }
#endif
    if (mode < 0)
    {
        return 1;
    }
    /* Xlib uses the process locale for WM_NAME; the library does not change it for the application. */
    if (!setlocale(LC_CTYPE, ""))
    {
        return 1;
    }
    scene.dark = (mode == 2 || mode == 4);
    scene.app = tkui_app_create();
    if (!scene.app)
    {
        return 1;
    }
    if (tkui_app_set_preset(scene.app,
                            TKUI_THEME_BLUE,
                            (mode == 2 || mode == 4) ? TKUI_THEME_MODE_DARK
                                                     : TKUI_THEME_MODE_LIGHT) != TKUI_OK)
    {
        goto cleanup;
    }
    window =
        tkui_window_create_utf8(scene.app, "Tactik UI — SDL3 / C99", 520, mode >= 3 ? 520 : 980);
    if (!window || tkui_window_begin_update(window) != TKUI_OK)
    {
        goto cleanup;
    }
    root = sdl_app_scene_viewport(window);
    if (!root)
    {
        goto cleanup;
    }
    bar = tkui_menu_bar(root);
    if (!tkui_label_utf8(root, "Public UTF-8 API"))
    {
        goto cleanup;
    }
    form = tkui_form_layout(root, 2);
    if (!form || !tkui_label_utf8(form, "Name"))
    {
        goto cleanup;
    }
    name = tkui_edit_line_utf8(form, "Hello, SDL3!");
    if (!tkui_label_utf8(form, "Password"))
    {
        goto cleanup;
    }
    password = tkui_edit_line_utf8(form, "secret");
    if (sdl_app_scene_numbers(root) != TKUI_OK)
    {
        goto cleanup;
    }
    toggle = tkui_button_utf8(root, "Switch theme");
    choice = tkui_toggle_button_utf8(root, "Three states");
    repeat = tkui_repeat_button_utf8(root, "Hold to repeat");
    link = tkui_hyperlink_button_utf8(root, "Go to first field");
    menu_row = tkui_row_layout(root);
    dropdown = tkui_drop_down_button_utf8(menu_row, "Menu");
    split = tkui_split_button_utf8(menu_row, "Action");
    toggle_split = tkui_toggle_split_button_utf8(menu_row, "Mark");
    choices_row = tkui_row_layout(root);
    check = tkui_checkbox_utf8(choices_row, "Check");
    first_radio = tkui_radio_button_utf8(choices_row, "First");
    second_radio = tkui_radio_button_utf8(choices_row, "Second");
    toggle_switch = tkui_toggle_switch_utf8(root, "Apply immediately");
    progress_row = tkui_row_layout(root);
    progress = tkui_progress_bar(progress_row, 35);
    busy = tkui_progress_bar(progress_row, 0);
    ring = tkui_progress_spinner(progress_row, 35);
    spinner = tkui_spinner(progress_row);
    tkui_label_utf8(root, "Sliders: live | on release (reversed)");
    slider_row = tkui_row_layout(root);
    slider = tkui_slider(slider_row, 35);
    delayed_slider = tkui_slider(slider_row, 35);
    tkui_label_utf8(root, "Images: Zoom | Fill | GIF (25%)");
    picture_row = tkui_row_layout(root);
    zoom = tkui_picture_box(picture_row);
    fill = tkui_picture_box(picture_row);
    animated = tkui_gif_animation(picture_row);
    /* A small fill of the common star is visible next to the images. */
    rating = tkui_rating_control(picture_row, 3.5);
    tkui_label_utf8(root, "Lists: F2 to edit; Ctrl, Shift, Space, Enter");
    /* The handle allows you to change the width of two lists without separate OS windows. */
    list_row = tkui_splitter(root, TKUI_HORIZONTAL);
    list = tkui_list_view(list_row);
    box = tkui_list_box(list_row);
    scene.name = name;
    footer = tkui_label_utf8(root,
                             "Tab: next field. Use dark or light to change the theme.\n"
                             "Context menu: right-click or Shift+F10.");
    scene.status = tkui_badge_utf8(root, "Ready");
    if (!scene.status || !toggle || !choice || !repeat || !link ||
        tkui_on_event_utf8(link, sdl_app_scene_changed, &scene, NULL) != TKUI_OK ||
        tkui_on_event_utf8(repeat, sdl_app_scene_changed, &scene, NULL) != TKUI_OK ||
        tkui_toggle_button_set_three_state(choice, 1) != TKUI_OK ||
        tkui_toggle_button_set_state(choice, TKUI_CHECKED) != TKUI_OK ||
        sdl_app_scene_configure(window, form, name, password, footer) != TKUI_OK ||
        sdl_app_scene_menu(window, &scene) != TKUI_OK ||
        sdl_app_scene_bar(&scene, bar) != TKUI_OK ||
        sdl_app_scene_command_buttons(&scene, dropdown, split, toggle_split) != TKUI_OK ||
        sdl_app_scene_choices(&scene, check, first_radio, second_radio, toggle_switch) != TKUI_OK ||
        sdl_app_scene_progress(&scene, progress, busy, ring, spinner) != TKUI_OK ||
        sdl_app_scene_sliders(&scene, slider_row, slider, delayed_slider) != TKUI_OK ||
        sdl_app_scene_pictures(picture_row, zoom, fill, animated) != TKUI_OK ||
        sdl_app_scene_rating(&scene, rating) != TKUI_OK ||
        sdl_app_scene_lists(&scene, list_row, list, box) != TKUI_OK ||
        sdl_app_scene_tree(root, &scene) != TKUI_OK ||
        tkui_button_set_variant(toggle, TKUI_BUTTON_SECONDARY) != TKUI_OK ||
        tkui_button_load_memory(toggle, sdl_app_icon, sizeof(sdl_app_icon)) != TKUI_OK ||
        tkui_button_set_image_extent(toggle, 24, 12) != TKUI_OK ||
        tkui_on_event_utf8(toggle, sdl_app_scene_changed, &scene, NULL) != TKUI_OK ||
        tkui_on_event_utf8(name, sdl_app_scene_changed, &scene, NULL) != TKUI_OK ||
        tkui_window_end_update(window) != TKUI_OK)
    {
        goto cleanup;
    }
    tkui_window_show(window);
    if (tkui_app_last_status(scene.app) != TKUI_OK)
    {
        goto cleanup;
    }
#ifdef TACTIK_EXAMPLE_SMOKE
    if (!sdl_app_smoke_start(&smoke, mode, &scene))
    {
        goto cleanup;
    }
#endif
    result = tkui_app_run(scene.app);
#ifdef TACTIK_EXAMPLE_SMOKE
    result = sdl_app_smoke_finish(
        &smoke, scene.app, result, scene.menu_commands, scene.list_activated, &scene);
#else
    if (tkui_app_last_status(scene.app) != TKUI_OK)
    {
        result = 1;
    }
#endif

cleanup:
    /* Closing an incomplete package on error does not start the partial scene measurement. */
    tkui_app_destroy(scene.app);
    return result;
}
