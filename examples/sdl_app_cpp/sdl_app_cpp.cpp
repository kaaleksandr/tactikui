/** @file sdl_app_cpp.cpp @brief A public SDL example with C++14 RAII, typed components and UTF-8 events. */
#include <tactik/tkui_utf8.hpp>
#include "../shared/sdl_app_scene.h"
#include "../shared/sdl_app_options.h"
#ifdef TACTIK_EXAMPLE_SMOKE
#include "sdl_app_smoke.h"
#endif
#include "../shared/sdl_app_icon.h"

/**
 * @brief Builds a C++14 scene with blue accent, form, and async dialog on top of the UTF-8 backend.
 * @param argc Number of CRT arguments; not less than 1.
 * @param argv Borrowing CRT arguments; without parameters works interactively.
 * @return 0 after normal shutdown/successful smoke, otherwise 1; RAII releases resources.
 */
int main(int argc, char **argv)
{
    sdl_app_scene scene = {};
#ifdef TACTIK_EXAMPLE_SMOKE
    sdl_app_smoke smoke;
#endif
    const int mode = sdl_app_example_mode(argc, argv);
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
    /* Initialize the system symbol locale to SDL/Xlib and create the Unicode header. */
    if (!setlocale(LC_CTYPE, ""))
    {
        return 1;
    }
    tactik::application app;
    if (!app || app.preset(TKUI_THEME_BLUE,
                           (mode == 2 || mode == 4) ? TKUI_THEME_MODE_DARK
                                                    : TKUI_THEME_MODE_LIGHT) != TKUI_OK)
    {
        return 1;
    }
    scene.app = app.get();
    scene.dark = (mode == 2 || mode == 4);
    tactik::window window(app, L"Tactik UI — SDL3 / C++14", 520, mode >= 3 ? 520 : 980);
    if (!window)
    {
        return 1;
    }
    window.begin_update();
    if (window.status() != TKUI_OK)
    {
        return 1;
    }
    /* The common ScrollView keeps the form accessible when the window is minimized. */
    const tactik::widget root(sdl_app_scene_viewport(window.get()), app.get());
    if (!root)
    {
        return 1;
    }
    const auto bar = root.menu_bar();
    const auto caption = root.label(L"Public API — C++14 RAII");
    const auto form = root.form_layout(2);
    if (!form || !form.label(L"Name"))
    {
        return 1;
    }
    const auto name = form.edit_line(L"Hello, SDL3!");
    if (!form.label(L"Password"))
    {
        return 1;
    }
    const auto password = form.edit_line(L"secret");
    if (sdl_app_scene_numbers(root.get()) != TKUI_OK)
    {
        return 1;
    }
    const auto toggle = root.button(L"Switch theme");
    const auto choice = root.toggle_button(L"Three states");
    const auto repeat = root.repeat_button(L"Hold to repeat");
    const auto link = root.hyperlink_button(L"Go to first field");
    const auto menu_row = root.row_layout();
    const auto dropdown = menu_row.drop_down_button(L"Menu");
    const auto split = menu_row.split_button(L"Action");
    const auto toggle_split = menu_row.toggle_split_button(L"Mark");
    const auto choices_row = root.row_layout();
    const auto check = choices_row.checkbox(L"Check");
    const auto first_radio = choices_row.radio_button(L"First");
    const auto second_radio = choices_row.radio_button(L"Second");
    const auto toggle_switch = root.toggle_switch(L"Apply immediately");
    const auto progress_row = root.row_layout();
    const auto progress = progress_row.progress_bar(35);
    const auto busy = progress_row.progress_bar();
    const auto ring = progress_row.progress_spinner(35);
    const auto spinner = progress_row.spinner();
    root.label(L"Sliders: live | on release (reversed)");
    const auto slider_row = root.row_layout();
    const auto slider = slider_row.slider(35);
    const auto delayed_slider = slider_row.slider(35);
    root.label(L"Images: Zoom | Fill | GIF (25%)");
    const auto picture_row = root.row_layout();
    const auto zoom = picture_row.picture_box();
    const auto fill = picture_row.picture_box();
    const auto animated = picture_row.gif_animation();
    /* C++14 uses the same factory and common fractional evaluation renderer. */
    const auto rating = picture_row.rating_control(3.5);
    root.label(L"Lists: F2 to edit; Ctrl, Shift, Space, Enter");
    /* The handle allows you to change the width of two lists without separate OS windows. */
    const auto list_row = root.splitter(TKUI_HORIZONTAL);
    const auto list = list_row.list_view();
    const auto box = list_row.list_box();
    scene.name = name.get();
    const auto footer = root.label(L"Tab: next field. Use dark or light to change the theme.\n"
                                   L"Context menu: right-click or Shift+F10.");
    const auto status = root.badge(L"Ready");
    scene.status = status.get();
    if (!caption || !status || !toggle || !choice || !repeat || !link ||
        sdl_app_scene_pictures(picture_row.get(), zoom.get(), fill.get(), animated.get()) !=
            TKUI_OK ||
        sdl_app_scene_rating(&scene, rating.get()) != TKUI_OK ||
        sdl_app_scene_lists(&scene, list_row.get(), list.get(), box.get()) != TKUI_OK ||
        sdl_app_scene_tree(root.get(), &scene) != TKUI_OK ||
        choice.three_state(true).state(TKUI_CHECKED).status() != TKUI_OK ||
        tkui_button_set_variant(toggle.get(), TKUI_BUTTON_SECONDARY) != TKUI_OK ||
        toggle.image_memory(sdl_app_icon, sizeof(sdl_app_icon)).image_extent(24, 12).status() !=
            TKUI_OK ||
        sdl_app_scene_configure(
            window.get(), form.get(), name.get(), password.get(), footer.get()) != TKUI_OK ||
        sdl_app_scene_menu(window.get(), &scene) != TKUI_OK ||
        sdl_app_scene_bar(&scene, bar.get()) != TKUI_OK ||
        sdl_app_scene_progress(&scene, progress.get(), busy.get(), ring.get(), spinner.get()) !=
            TKUI_OK ||
        sdl_app_scene_sliders(&scene, slider_row.get(), slider.get(), delayed_slider.get()) !=
            TKUI_OK ||
        sdl_app_scene_command_buttons(&scene, dropdown.get(), split.get(), toggle_split.get()) !=
            TKUI_OK ||
        sdl_app_scene_choices(
            &scene, check.get(), first_radio.get(), second_radio.get(), toggle_switch.get()) !=
            TKUI_OK)
    {
        return 1;
    }
    /**
     * @brief Passes the UTF-8 event to the common logic; scene lives longer than window and binding.
     * @param event Borrowed snapshot modifiable before return; FINISHED text is not NULL.
     * @return Returns nothing; the theme change is done in the UI thread.
     */
    const auto changed = [&scene](tkui_event_utf8 &event) noexcept
    {
        sdl_app_scene_changed(&event, &scene);
    };
    if (tactik::utf8::on_event(name, changed) != TKUI_OK ||
        tactik::utf8::on_event(toggle, changed) != TKUI_OK ||
        tactik::utf8::on_event(repeat, changed) != TKUI_OK ||
        tactik::utf8::on_event(link, changed) != TKUI_OK)
    {
        return 1;
    }
    window.end_update().show();
    if (window.status() != TKUI_OK || app.last_status() != TKUI_OK)
    {
        return 1;
    }
#ifdef TACTIK_EXAMPLE_SMOKE
    if (!sdl_app_smoke_start(&smoke, mode, &scene))
    {
        return 1;
    }
#endif
    const int result = app.run();
#ifdef TACTIK_EXAMPLE_SMOKE
    return sdl_app_smoke_finish(
        &smoke, app.get(), result, scene.menu_commands, scene.list_activated, &scene);
#else
    return app.last_status() == TKUI_OK ? result : 1;
#endif
}
