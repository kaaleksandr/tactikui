/** @file test_sdl_app_color.c @brief General RGB dialog: real router, palette and atomicity. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs the violation independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression The borrowed static text of the expression; not NULL.
 * @param line Source line number.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
        ++failures;
    }
}

#define CHECK(expression) check(!!(expression), #expression, __LINE__)

#ifdef TACTIK_SDL_APP_TEXT
#include "../../src/platform/tkui_sdl_app_text_internal.h"

/** @brief The test context lives until the application and all bindings are removed. */
typedef struct color_case
{
    tkui_app *app;
    tkui_window *owner, *peer;
    int action, calls, frames;
    tkui_color preview;
    int preview_calls;
} color_case;

/**
 * @brief Captures each working RGB value reported before confirmation.
 * @param color The working color in 0x00RRGGBB format.
 * @param context Borrowed test case, not NULL.
 * @return No return value. Records the latest value and invocation count.
 */
static void record_preview(tkui_color color, void *context)
{
    color_case *value = (color_case *)context;
    value->preview = color;
    ++value->preview_calls;
}

/**
 * @brief Finds the custom button by the visible UTF-8 caption.
 * @param window Live dialog window held; not NULL.
 * @param text Borrowed caption with zero; not NULL.
 * @return Borrowing handle or NULL; search does not allocate memory.
 */
static tkui_widget *find_button(tkui_window *window, const char *text)
{
    tkui_widget *node;
    for (node = window; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        char caption[96];
        if (node->state.kind == TKUI_BUTTON && tkui_get_text_utf8(node, caption, sizeof(caption)) &&
            !strcmp(caption, text))
        {
            return node;
        }
    }
    return NULL;
}

/**
 * @brief Converges full and partial frame of the whole scene and HC priority over sample colors.
 * @param window The visible window retained after the first prepare; not NULL.
 * @param high_contrast A non-zero value temporarily draws a system contrast theme.
 * @return Returns nothing; restores the source theme and derived resources.
 */
static void check_frame(tkui_window *window, int high_contrast)
{
    tkui_app *app = window->state.app;
    tkui_theme previous = app->state.effective_theme;
    int previous_contrast = app->state.high_contrast;
    tkui_sdl_app_sdk_guard guard;
    SDL_Surface *surface;
    void *native = NULL;
    unsigned char *copy;
    size_t size;
    tkui_core_rect clip = { 11, 13, 219, 157 };
    if (high_contrast)
    {
        tkui_theme_high_contrast(&app->state.effective_theme);
        app->state.high_contrast = 1;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    CHECK(tkui_sdl_app_text_stage(window, &app->state.effective_theme, app->state.high_contrast) ==
          TKUI_OK);
    tkui_sdl_app_text_finish(window, 1);
    CHECK(tkui_sdl_app_layout_window(window) == TKUI_OK);
    CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(window->canvas,
                                 app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    surface = SDL_GetWindowSurface((SDL_Window *)native);
    CHECK(surface);
    if (surface)
    {
        size = (size_t)surface->pitch * surface->h;
        copy = (unsigned char *)SDL_malloc(size);
        CHECK(copy);
        if (copy)
        {
            memcpy(copy, surface->pixels, size);
            CHECK(tkui_sdl_canvas_invalidate(window->canvas, &clip) == TKUI_SDL_OK);
            CHECK(tkui_sdl_canvas_render(window->canvas,
                                         app->state.effective_theme.background,
                                         tkui_sdl_app_text_draw,
                                         window) == TKUI_SDL_OK);
            CHECK(!memcmp(copy, surface->pixels, size));
            SDL_free(copy);
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    if (high_contrast)
    {
        tkui_widget *swatch = NULL, *node;
        Uint8 red = 0, green = 0, blue = 0, alpha = 0;
        for (node = window; node;
             node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
        {
            char tooltip[32];
            if (node->state.kind == TKUI_BUTTON &&
                tkui_get_tooltip_utf8(node, tooltip, sizeof(tooltip)) &&
                !strcmp(tooltip, "#FF3838"))
            {
                swatch = node;
                break;
            }
        }
        CHECK(swatch);
        if (swatch && surface)
        {
            int x = swatch->state.layout_bounds.left + 5;
            int y = (swatch->state.layout_bounds.top + swatch->state.layout_bounds.bottom) / 2;
            CHECK(SDL_ReadSurfacePixel(surface, x, y, &red, &green, &blue, &alpha));
            CHECK((((tkui_color)red << 16) | ((tkui_color)green << 8) | blue) ==
                  app->state.effective_theme.accent);
        }
        app->state.effective_theme = previous;
        app->state.high_contrast = previous_contrast;
        guard = tkui_sdl_app_sdk_enter(app);
        CHECK(tkui_sdl_app_text_stage(window, &previous, previous_contrast) == TKUI_OK);
        tkui_sdl_app_text_finish(window, 1);
        CHECK(tkui_sdl_app_layout_window(window) == TKUI_OK);
        CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
        tkui_sdl_app_sdk_leave(app, guard);
    }
}

/**
 * @brief Puts the actual pointer-click inside the calculated button of the own scene.
 * @param window A live window with calculated physical bounds; not NULL.
 * @param button A live visible button of the same window; not NULL.
 * @return Returns nothing; the global cursor and focus are not moved.
 */
static void click(tkui_window *window, tkui_widget *button)
{
    SDL_Event event = { 0 };
    tkui_widget *ancestor;
    void *native = NULL;
    float x, y;
    CHECK(button);
    if (!button)
    {
        return;
    }
    for (ancestor = button->state.parent; ancestor; ancestor = ancestor->state.parent)
    {
        if (ancestor->state.kind == TKUI_SCROLL_VIEW)
        {
            CHECK(tkui_scroll_view_scroll_into_view(ancestor, button) == TKUI_OK);
        }
    }
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    CHECK(button->state.layout_placed);
    x = (button->state.layout_bounds.left + button->state.layout_bounds.right) * 0.5f *
        window->size.width / window->size.pixel_width;
    y = (button->state.layout_bounds.top + button->state.layout_bounds.bottom) * 0.5f *
        window->size.height / window->size.pixel_height;
    CHECK(x >= 0 && y >= 0 && x < window->size.width && y < window->size.height);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID((SDL_Window *)native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = x;
    event.button.y = y;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Sets the addressed CLOSE peer to perform the check inside the nested runner.
 * @param window A live custom window; not NULL.
 * @return Returns nothing; the SDK result is checked.
 */
static void queue_close(tkui_window *window)
{
    SDL_Event event = { 0 };
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = SDL_GetWindowID((SDL_Window *)native);
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Replaces the selected contents of the RGB field with the confirmed TEXT and presses Enter.
 * @param window Live visible dialog; not NULL.
 * @param channel The live RGB NumberBox of this window; not NULL, gets the logical focus.
 * @return Returns nothing; text and command go through the real SDL queue.
 */
static void enter_number(tkui_window *window, tkui_widget *channel)
{
    SDL_Event event = { 0 };
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    tkui_focus(channel);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID((SDL_Window *)native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.key.key = SDLK_A;
    event.key.mod = SDL_KMOD_CTRL;
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.text.text = "12";
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.key.key = SDLK_RETURN;
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_KEY_UP;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Checks the working scene and puts commands in the actual SDL router dialog.
 * @param event Borrowed CLOSE peer; not NULL, canceled.
 * @param context Borrowed color_case; not NULL, lives until the application is deleted.
 * @return Returns nothing; actions check OK/CANCEL, palette, OOM, and invalid draft.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    color_case *value = (color_case *)context;
    tkui_window *dialog = value->app->state.windows;
    tkui_widget *node, *hex = NULL, *channels[3] = { 0 };
    int count = 0;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    ++value->calls;
    CHECK(dialog != value->owner && dialog != value->peer);
    CHECK(dialog->text && !strcmp(dialog->text, "Choose color"));
    if (dialog == value->owner || dialog == value->peer || !dialog->text ||
        strcmp(dialog->text, "Choose color"))
    {
        return;
    }
    CHECK(value->owner->dialog_blocked == (value->action != 8));
    CHECK(tkui_get_enabled(value->owner) == (value->action == 8));
    CHECK(tkui_get_enabled(value->peer));
    if (value->frames && (value->action == 0 || value->action == 9))
    {
        check_frame(dialog, value->action == 9);
    }
    if (value->frames && value->action == 0 && SDL_getenv("TACTIK_COLOR_PREVIEW"))
    {
        void *native = NULL;
        CHECK(tkui_sdl_window_native_handle(dialog->native, &native) == TKUI_SDL_OK);
        CHECK(SDL_SaveBMP(SDL_GetWindowSurface((SDL_Window *)native),
                          SDL_getenv("TACTIK_COLOR_PREVIEW")));
    }
    for (node = dialog; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, dialog))
    {
        if (node->state.kind == TKUI_EDIT_LINE)
        {
            hex = node;
        }
        if (node->state.kind == TKUI_NUMBER_BOX)
        {
            if (count > 0 && count <= 3)
            {
                channels[count - 1] = node;
            }
            ++count;
        }
        if (node->state.kind == TKUI_BUTTON &&
            node->state.style.override_mask & TKUI_STYLE_BACKGROUND)
        {
            CHECK(tkui_color_contrast(node->state.style.background, node->state.style.text) >= 4.5);
            CHECK(tkui_color_contrast(node->state.style.background, node->state.style.border) >= 3);
        }
    }
    CHECK(count == 4);
    if (value->calls > 1)
    {
        CHECK(find_button(dialog, "Apply"));
        click(dialog,
              find_button(dialog, value->action == 2 || value->action == 3 ? "Apply" : "Cancel"));
        return;
    }
    if (value->action == 4)
    {
        tkui_window_destroy(value->owner);
        return;
    }
    if (value->action == 12)
    {
        CHECK(hex);
        if (hex)
        {
            CHECK(tkui_edit_line_select_all(hex) == TKUI_OK);
            CHECK(tkui_edit_line_replace_selection_utf8(hex, "#a2B3c4") == TKUI_OK);
            CHECK(value->preview_calls == 1 && value->preview == 0xa2b3c4u);
            CHECK(tkui_number_box_get_value(channels[0]) == 162);
            CHECK(tkui_number_box_get_value(channels[1]) == 179);
            CHECK(tkui_number_box_get_value(channels[2]) == 196);
        }
        click(dialog, find_button(dialog, "Apply"));
        return;
    }
    if (value->action == 1 || value->action == 3 || value->action == 5 || value->action >= 10)
    {
        CHECK(tkui_number_box_set_value(channels[0], 12.4) == TKUI_OK);
        CHECK(tkui_number_box_set_value(channels[1], 34.5) == TKUI_OK);
        CHECK(tkui_number_box_set_value(channels[2], 56) == TKUI_OK);
    }
    if (value->action == 2)
    {
        click(dialog, find_button(dialog, "4: #030609"));
        queue_close(value->peer);
        return;
    }
    if (value->action == 3)
    {
        click(dialog, find_button(dialog, "Save to custom color 1"));
        queue_close(value->peer);
        return;
    }
    if (value->action == 5)
    {
        /* The first sample entry on OK will fail; the clearing should preserve the original options. */
        tkui_test_fail_allocations_after(0);
    }
    if (value->action == 6)
    {
        CHECK(tkui_number_box_clear(channels[0]) == TKUI_OK);
        click(dialog, find_button(dialog, "Apply"));
        queue_close(value->peer);
        return;
    }
    if (value->action == 7)
    {
        click(dialog, find_button(dialog, "Show custom colors"));
        queue_close(value->peer);
        return;
    }
    if (value->action == 10)
    {
        enter_number(dialog, channels[0]);
        return;
    }
    click(dialog,
          find_button(dialog,
                      value->action == 0 || value->action == 8 || value->action == 9 ? "Cancel"
                                                                                     : "Apply"));
}

/**
 * @brief Tests a single user script on the selected preset.
 * @param action Action 0..12; 8 - no owner, 9 - HC, 10 - keyboard, 11 - large theme,
 *               12 - hexadecimal input with live preview.
 * @param preset Public light/dark theme preset.
 * @param mode LIGHT or DARK.
 * @return Does not return anything; checks the atomicity of options and the absence of own leaks.
 */
static void test_dialog(int action, tkui_theme_preset preset, tkui_theme_mode mode)
{
    size_t live = tkui_test_live_allocations();
    color_case value = { 0 };
    tkui_color_dialog_options options = { 0 }, before;
    tkui_dialog_result result;
    tkui_status status;
    int index;
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return;
    }
    CHECK(tkui_app_set_preset(value.app, preset, mode) == TKUI_OK);
    if (action == 11)
    {
        tkui_theme theme = value.app->state.effective_theme;
        theme.font_size = 24;
        theme.spacing = 16;
        theme.control_height = 48;
        theme.radius = 11;
        CHECK(tkui_app_set_theme(value.app, &theme) == TKUI_OK);
    }
    value.owner = tkui_window_create_utf8(value.app, "color owner", 160, 100);
    value.peer = tkui_window_create_utf8(value.app, "color peer", 160, 100);
    value.action = action;
    value.frames = 1;
    options.color = 0x102030;
    options.show_full_palette = action == 7 ? 0 : -7;
    for (index = 0; index < 16; ++index)
    {
        options.custom_colors[index] = (tkui_color)(index * 0x010203);
    }
    before = options;
    CHECK(value.owner && value.peer);
    if (value.owner && value.peer)
    {
        CHECK(tkui_on_event_utf8(value.peer, receive, &value, NULL) == TKUI_OK);
        tkui_window_show(value.owner);
        tkui_window_show(value.peer);
        queue_close(value.peer);
        if (action == 12)
        {
            result = tkui_color_dialog_show_preview(
                value.app, value.owner, &options, record_preview, &value);
        }
        else
        {
            result = tkui_color_dialog_show(value.app, action == 8 ? NULL : value.owner, &options);
        }
        status = tkui_app_last_status(value.app);
        tkui_test_reset_allocations();
        CHECK(result == (action == 5 ? TKUI_DIALOG_NONE
                         : action == 0 || action == 4 || (action >= 6 && action <= 9)
                             ? TKUI_DIALOG_CANCEL
                             : TKUI_DIALOG_OK));
        CHECK(status == (action == 5 ? TKUI_ERROR_MEMORY : TKUI_OK));
        CHECK(value.calls == (action == 2 || action == 3 || action == 6 || action == 7 ? 2 : 1));
        CHECK(!value.owner->dialog_blocked);
        CHECK(options.show_full_palette == before.show_full_palette);
        if (result == TKUI_DIALOG_OK)
        {
            CHECK(options.color == (action == 2    ? 0x030609u
                                    : action == 12 ? 0xa2b3c4u
                                                   : 0x0c2338u));
            if (action == 3)
            {
                before.custom_colors[0] = 0x0c2338;
            }
            CHECK(!memcmp(
                options.custom_colors, before.custom_colors, sizeof(options.custom_colors)));
        }
        else
        {
            CHECK(!memcmp(&options, &before, sizeof(options)));
        }
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Checks for errors at different stages of the factory, from the first selection to the finished scene.
 * @return Returns nothing; checks for saving options and releasing partial widgets.
 */
static void test_creation_failures(void)
{
    static const size_t attempts[] = { 0, 1, 2, 3, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048 };
    size_t live = tkui_test_live_allocations(), index;
    color_case value = { 0 };
    tkui_color_dialog_options options = { 0 }, before;
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return;
    }
    value.owner = tkui_window_create_utf8(value.app, "OOM owner", 160, 100);
    value.peer = tkui_window_create_utf8(value.app, "OOM peer", 160, 100);
    options.color = 0x123456;
    options.show_full_palette = 1;
    before = options;
    CHECK(value.owner && value.peer);
    if (value.owner && value.peer)
    {
        CHECK(tkui_on_event_utf8(value.peer, receive, &value, NULL) == TKUI_OK);
        tkui_window_show(value.owner);
        tkui_window_show(value.peer);
        for (index = 0; index < sizeof(attempts) / sizeof(attempts[0]); ++index)
        {
            tkui_dialog_result result;
            tkui_status status;
            value.calls = 0;
            queue_close(value.peer);
            tkui_test_fail_allocations_after(attempts[index]);
            result = tkui_color_dialog_show(value.app, value.owner, &options);
            status = tkui_app_last_status(value.app);
            tkui_test_reset_allocations();
            CHECK(result == TKUI_DIALOG_NONE || result == TKUI_DIALOG_CANCEL);
            CHECK(status == (result == TKUI_DIALOG_NONE ? TKUI_ERROR_MEMORY : TKUI_OK));
            CHECK(!memcmp(&options, &before, sizeof(options)));
            CHECK(!value.owner->dialog_blocked);
            /* Failure before run leaves your test CLOSE in the queue; there are no foreign windows here. */
            SDL_FlushEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
        }
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
}

/**
 * @brief Drives the gradient editor through the live SDL window and public numeric widgets.
 * @param event Borrowed peer close event, canceled so the script can continue.
 * @param context Borrowed color_case, live for the duration of the modal run.
 * @return Nothing.
 */
static void receive_gradient(tkui_event_utf8 *event, void *context)
{
    color_case *value = (color_case *)context;
    tkui_window *window = value->app->state.windows;
    tkui_widget *node;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    ++value->calls;
    if (value->calls == 1)
    {
        const char *path = SDL_getenv("TACTIK_GRADIENT_PREVIEW");
        check_frame(window, 0);
        if (path)
        {
            void *native = NULL;
            CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
            CHECK(SDL_SaveBMP(SDL_GetWindowSurface((SDL_Window *)native), path));
        }
        click(window, find_button(window, "Add stop"));
        queue_close(value->peer);
        return;
    }
    if (value->calls == 2)
    {
        int fields = 0;
        CHECK(find_button(window, "67%"));
        for (node = window; node;
             node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
        {
            tkui_widget *label =
                node->labelled_by
                    ? tkui_core_tree_find(&tkui_sdl_app_tree, window, node->labelled_by)
                    : NULL;
            char caption[32];
            if (node->state.kind == TKUI_NUMBER_BOX && label &&
                tkui_get_text_utf8(label, caption, sizeof(caption)))
            {
                if (!strcmp(caption, "Opacity (%)"))
                {
                    CHECK(tkui_number_box_set_value(node, 50) == TKUI_OK);
                    ++fields;
                }
                else if (!strcmp(caption, "Position (%)"))
                {
                    CHECK(tkui_number_box_set_value(node, 72) == TKUI_OK);
                    ++fields;
                }
            }
        }
        CHECK(fields == 3);
        click(window, find_button(window, "Copy CSS"));
        queue_close(value->peer);
        return;
    }
    {
        char *css = SDL_GetClipboardText();
        CHECK(css && strstr(css, "linear-gradient(90deg in srgb"));
        CHECK(css && strstr(css, "80 72%"));
        SDL_free(css);
    }
    click(window, find_button(window, value->action ? "Cancel" : "Apply"));
}

/**
 * @brief Checks stop edits, clipboard export and atomic confirmation or cancellation.
 * @param cancel Nonzero to cancel after editing and exporting.
 * @return Nothing.
 */
static void test_gradient(int cancel)
{
    size_t live = tkui_test_live_allocations();
    color_case value = { 0 };
    tkui_color_editor_options options = { 0 }, before;
    char *clipboard;
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return;
    }
    clipboard = SDL_GetClipboardText();
    value.action = cancel;
    CHECK(tkui_app_set_preset(value.app, TKUI_THEME_BLUE, TKUI_THEME_MODE_DARK) == TKUI_OK);
    value.owner = tkui_window_create_utf8(value.app, "gradient owner", 160, 100);
    value.peer = tkui_window_create_utf8(value.app, "gradient peer", 160, 100);
    options.solid.color = 0x112233;
    options.opacity = 100;
    options.edit_gradient = 1;
    options.angle = 90;
    options.stop_count = 3;
    options.stops[0] = (tkui_gradient_stop){ 0x08d8d2, 100, 0 };
    options.stops[1] = (tkui_gradient_stop){ 0x0078ff, 100, 35 };
    options.stops[2] = (tkui_gradient_stop){ 0x8739f7, 100, 100 };
    before = options;
    CHECK(value.owner && value.peer);
    if (value.owner && value.peer)
    {
        CHECK(tkui_on_event_utf8(value.peer, receive_gradient, &value, NULL) == TKUI_OK);
        tkui_window_show(value.owner);
        tkui_window_show(value.peer);
        queue_close(value.peer);
        CHECK(tkui_color_editor_show(value.app, value.owner, &options) ==
              (cancel ? TKUI_DIALOG_CANCEL : TKUI_DIALOG_OK));
        CHECK(tkui_app_last_status(value.app) == TKUI_OK);
        CHECK(value.calls == 3);
        if (cancel)
        {
            CHECK(!memcmp(&before, &options, sizeof(options)));
        }
        else
        {
            CHECK(options.solid.color == before.solid.color && options.opacity == before.opacity);
            CHECK(options.stop_count == 4 && options.stops[2].position == 72 &&
                  options.stops[2].opacity == 50);
        }
    }
    if (clipboard)
    {
        SDL_SetClipboardText(clipboard);
        SDL_free(clipboard);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == live);
}

/** @brief The context menu retains its own settings until the external app_run returns. */
typedef struct menu_case
{
    color_case scene;
    tkui_color_dialog_options options;
    int calls;
} menu_case;

/**
 * @brief Opens the general color picker directly from the current MenuFlyout command.
 * @param event Borrowed UTF-8 MENU, not NULL; external events are ignored.
 * @param context Borrowed menu_case before application removal, not NULL.
 * @return Returns nothing; after cancellation, the external runner ends.
 */
static void receive_menu(tkui_event_utf8 *event, void *context)
{
    menu_case *value = (menu_case *)context;
    if (event->type != TKUI_MENU)
    {
        return;
    }
    ++value->calls;
    CHECK(event->value == 5);
    CHECK(tkui_color_dialog_show(value->scene.app, value->scene.owner, &value->options) ==
          TKUI_DIALOG_CANCEL);
    CHECK(!tkui_menu_is_open(event->source));
    tkui_app_quit(value->scene.app, 0);
}

/**
 * @brief Limits the error scripting of menus without calling the TUI from the worker.
 * @param context Borrowed from SDL_AtomicInt stop before join; not NULL.
 * @return Zero after stop, one after timeout/sending QUIT only to the current process.
 */
static int SDLCALL menu_timeout(void *context)
{
    SDL_AtomicInt *stop = (SDL_AtomicInt *)context;
    int attempt;
    for (attempt = 0; attempt < 500; ++attempt)
    {
        if (SDL_GetAtomicInt(stop))
        {
            return 0;
        }
        SDL_Delay(10);
    }
    {
        SDL_Event event = { 0 };
        event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&event);
    }
    return 1;
}

/**
 * @brief Checks the embedded runner and SDK popup lifetime when opened from the menu, as in the demo.
 * @return Returns nothing; the menu and the dialog itself are activated by the SDL queue.
 */
static void test_from_menu(void)
{
    size_t live = tkui_test_live_allocations();
    menu_case value = { 0 };
    tkui_widget *menu;
    tkui_menu_item_utf8 item = tkui_menu_item_default_utf8();
    SDL_Event event = { 0 };
    void *native = NULL;
    value.scene.app = tkui_app_create();
    CHECK(value.scene.app);
    if (!value.scene.app)
    {
        return;
    }
    value.scene.owner = tkui_window_create_utf8(value.scene.app, "menu owner", 180, 120);
    value.scene.peer = tkui_window_create_utf8(value.scene.app, "menu peer", 180, 120);
    CHECK(value.scene.owner && value.scene.peer);
    if (value.scene.owner && value.scene.peer)
    {
        CHECK(tkui_on_event_utf8(value.scene.peer, receive, &value.scene, NULL) == TKUI_OK);
        tkui_window_show(value.scene.peer);
        {
            tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(value.scene.app);
            /* Both Wayland top-levels must be mapped before opening the SDK popup owner. */
            CHECK(tkui_sdl_app_menu_prepare_owner(value.scene.peer) == TKUI_OK);
            tkui_sdl_app_sdk_leave(value.scene.app, guard);
        }
        tkui_window_show(value.scene.owner);
        menu = tkui_menu(value.scene.owner);
        CHECK(menu);
        if (menu)
        {
            SDL_AtomicInt stop = { 0 };
            SDL_Thread *watchdog;
            int timed_out = 1;
            item.text = "Choose color";
            item.command_id = 5;
            CHECK(tkui_menu_add_item_utf8(menu, -1, &item) >= 0);
            CHECK(tkui_on_event_utf8(menu, receive_menu, &value, NULL) == TKUI_OK);
            CHECK(tkui_menu_show_at(menu, value.scene.owner, 8, 8) == TKUI_OK);
            CHECK(tkui_menu_is_open(menu));
            /* The script starts after creating native windows; initial resize/focus is no longer needed. */
            SDL_PumpEvents();
            SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
            CHECK(tkui_sdl_window_native_handle(value.scene.owner->native, &native) == TKUI_SDL_OK);
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.windowID = SDL_GetWindowID((SDL_Window *)native);
            event.key.key = SDLK_DOWN;
            CHECK(SDL_PushEvent(&event));
            event.key.key = SDLK_RETURN;
            CHECK(SDL_PushEvent(&event));
            queue_close(value.scene.peer);
            watchdog = SDL_CreateThread(menu_timeout, "color-menu-watchdog", &stop);
            CHECK(watchdog);
            if (watchdog)
            {
                CHECK(tkui_app_run(value.scene.app) == 0);
                SDL_SetAtomicInt(&stop, 1);
                SDL_WaitThread(watchdog, &timed_out);
                CHECK(!timed_out);
                CHECK(value.calls == 1 && value.scene.calls == 1);
            }
        }
    }
    tkui_app_destroy(value.scene.app);
    CHECK(tkui_test_live_allocations() == live);
}
#endif

/**
 * @brief Checks arguments without UI and explicit minimal backend without text.
 * @return Returns nothing; incorrect options are not changed.
 */
static void test_arguments(void)
{
    tkui_app *app = tkui_app_create();
    tkui_color_dialog_options options = { 0 }, before;
    tkui_color_editor_options editor = { 0 };
    CHECK(app);
    if (!app)
    {
        return;
    }
    CHECK(tkui_color_dialog_show(app, NULL, NULL) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    options.color = 0x1000000;
    before = options;
    CHECK(tkui_color_dialog_show(app, NULL, &options) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&options, &before, sizeof(options)));
    options.color = 0;
    options.custom_colors[15] = 0x1000000;
    before = options;
    CHECK(tkui_color_dialog_show(app, NULL, &options) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&options, &before, sizeof(options)));
    editor.stop_count = 2;
    editor.stops[0].position = 60;
    editor.stops[1].position = 40;
    CHECK(tkui_color_editor_show(app, NULL, &editor) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(editor.stops[0].position == 60 && editor.stops[1].position == 40);
#ifndef TACTIK_SDL_APP_TEXT
    options.custom_colors[15] = 0;
    CHECK(tkui_color_dialog_show(app, NULL, &options) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
    editor.stops[0].position = 0;
    CHECK(tkui_color_editor_show(app, NULL, &editor) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
#endif
    tkui_app_destroy(app);
}

/**
 * @brief Launches the contract and user scenarios of the general color selection scene.
 * @return Zero on success, one on failure; all requests to TUI come from the UI thread.
 */
int main(void)
{
    size_t live = tkui_test_live_allocations();
    test_arguments();
#ifdef TACTIK_SDL_APP_TEXT
    {
        int action, preset, mode;
        for (action = 0; action < 13; ++action)
        {
            test_dialog(action, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT);
        }
        test_creation_failures();
        test_gradient(0);
        test_gradient(1);
        test_from_menu();
        for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
        {
            for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
            {
                test_dialog(1, (tkui_theme_preset)preset, (tkui_theme_mode)mode);
            }
        }
    }
#endif
    CHECK(tkui_test_live_allocations() == live);
    return failures ? 1 : 0;
}
