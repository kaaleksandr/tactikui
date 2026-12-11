/** @file sprite_theme_c.c @brief Preview the embedded Classic sprite theme in C99. */
#include "tactik/tkui_utf8.h"
#include <stdio.h>
#include <string.h>

/** @brief Application and matching atlas borrowed by the checkbox handler. */
typedef struct sprite_preview
{
    tkui_app *app;
    tkui_sprite_theme classic;
} sprite_preview;

/**
 * @brief Apply or clear the atlas when the preview checkbox changes.
 * @param event Non-null event borrowed until the handler returns.
 * @param context Non-null preview state owned by main and borrowed by the handler.
 * @return No return value. A failed change restores the previous checkbox state.
 */
static void sprites_changed(tkui_event_utf8 *event, void *context)
{
    sprite_preview *preview = (sprite_preview *)context;
    if (event->type == TKUI_CHANGE)
    {
        const int checked = tkui_get_checked(event->source);
        const tkui_status status =
            tkui_app_set_sprite_theme(preview->app, checked ? &preview->classic : NULL);
        if (status != TKUI_OK)
        {
            fprintf(stderr, "Could not change the sprite theme (%d).\n", (int)status);
            tkui_set_checked(event->source, !checked);
        }
    }
}

/**
 * @brief Create the sprite preview and run it until its window closes.
 * @param preview Non-null borrowed state with a live application and its embedded atlas.
 * @return Event loop result, or 1 if creating the preview fails.
 */
static int run_preview(sprite_preview *preview)
{
    tkui_window *window =
        tkui_window_create_utf8(preview->app, "Embedded sprites in C99", 400, 220);
    if (!window)
    {
        return 1;
    }

    tkui_widget *root = tkui_window_root(window);
    tkui_layout layout = tkui_layout_default();
    layout.padding = 20;
    layout.gap = 10;
    if (tkui_set_layout(root, &layout) != TKUI_OK)
    {
        return 1;
    }

    tkui_widget *use_sprites = tkui_checkbox_utf8(root, "Use Classic sprites");
    tkui_widget *toggle = tkui_toggle_button_utf8(root, "Toggle me");
    tkui_widget *disabled = tkui_toggle_button_utf8(root, "Disabled toggle");
    tkui_widget *progress = tkui_progress_bar(root, 65);
    if (!use_sprites || !toggle || !disabled || !progress ||
        tkui_progress_bar_set_show_text(progress, 1) != TKUI_OK ||
        tkui_on_event_utf8(use_sprites, sprites_changed, preview, NULL) != TKUI_OK)
    {
        return 1;
    }
    tkui_set_checked(use_sprites, 1);
    tkui_set_enabled(disabled, 0);

    tkui_window_show(window);
    return tkui_app_run(preview->app);
}

/**
 * @brief Select the palette and its corresponding embedded Classic atlas.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --dark for the dark palette and atlas.
 * @return Event loop result, or 1 if arguments or application setup fail.
 */
int main(int argc, char **argv)
{
    const int dark = argc == 2 && strcmp(argv[1], "--dark") == 0;
    if (argc != 1 && !dark)
    {
        fprintf(stderr, "Usage: sprite_theme_c [--dark]\n");
        return 1;
    }

    tkui_app *app = tkui_app_create();
    if (!app)
    {
        return 1;
    }

    sprite_preview preview = { app, tkui_sprite_theme_classic(dark) };
    tkui_status status = tkui_app_set_preset(
        app, TKUI_THEME_BLUE, dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT);
    if (status == TKUI_OK)
    {
        status = tkui_app_set_sprite_theme(app, &preview.classic);
    }
    if (status != TKUI_OK)
    {
        fprintf(stderr, "Could not initialize the sprite preview (%d).\n", (int)status);
    }

    const int result = status == TKUI_OK ? run_preview(&preview) : 1;
    tkui_app_destroy(app);
    return result;
}
