/** @file test_sdl_app_font_dialog.c @brief General font selection: classic/UTF-8, fields and save inputs. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include "../tkui_test_hooks.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression The borrowed static text of the condition, not NULL.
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

/**
 * @brief Checks for faulty structures without displaying and without reading beyond the names.
 * @return Returns nothing; the error preserves the entire input structure.
 */
static void test_arguments(void)
{
    tkui_app *app = tkui_app_create();
    tkui_font_dialog_options_utf8 options = { 0 }, before;
    tkui_font_dialog_options wide = { 0 };
    int invalid;
    CHECK(app);
    if (!app)
    {
        return;
    }
    CHECK(tkui_font_dialog_show_utf8(app, NULL, NULL) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_font_dialog_show(app, NULL, NULL) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
    for (invalid = 0; invalid < 8; ++invalid)
    {
        memset(&options, 0, sizeof(options));
        if (invalid == 0)
        {
            options.font_size = 97;
        }
        else if (invalid == 1)
        {
            options.font_weight = 1001;
        }
        else if (invalid == 2)
        {
            options.font_italic = 2;
        }
        else if (invalid == 3)
        {
            options.color = 0x1000000;
        }
        else if (invalid == 4)
        {
            memset(options.font_family, 'a', sizeof(options.font_family));
        }
        else if (invalid == 5)
        {
            memcpy(options.font_family, "bad\xc0\x80", 6);
        }
        else if (invalid == 6)
        {
            memset(options.font_family, 'a', 32);
        }
        else
        {
            int index;
            for (index = 0; index < 16; ++index)
            {
                memcpy(options.font_family + index * 4, "🚀", 4);
            }
        }
        before = options;
        CHECK(tkui_font_dialog_show_utf8(app, NULL, &options) == TKUI_DIALOG_NONE);
        CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
        CHECK(!memcmp(&options, &before, sizeof(options)));
    }
    wide.font_family[0] = (wchar_t)0xd800;
    CHECK(tkui_font_dialog_show(app, NULL, &wide) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_ARGUMENT);
#ifndef TACTIK_FONT_DIALOG_TEST
    memset(&options, 0, sizeof(options));
    CHECK(tkui_font_dialog_show_utf8(app, NULL, &options) == TKUI_DIALOG_NONE);
    CHECK(tkui_app_last_status(app) == TKUI_ERROR_UNSUPPORTED);
#endif
    tkui_app_destroy(app);
}

#ifdef TACTIK_FONT_DIALOG_TEST
/** @brief The context lives until the application is deleted; expected stores the canonical name from the UI. */
typedef struct font_case
{
    tkui_app *app;
    tkui_window *owner, *peer;
    char expected[TKUI_FONT_FAMILY_UTF8_CAPACITY];
    int action, calls, high_contrast;
} font_case;

/**
 * @brief Sets the addressed CLOSE peer for checking inside the nested runner.
 * @param window A live custom UI thread window, not NULL.
 * @return Returns nothing; the SDL result is checked.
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
 * @brief Searches for a component by its public UTF-8 text and appearance.
 * @param window A held live dialog, not NULL.
 * @param kind The required public type of the component.
 * @param text Borrowed caption with zero, not NULL.
 * @return Borrowed component or NULL; no memory is allocated.
 */
static tkui_widget *find_text(tkui_window *window, tkui_widget_kind kind, const char *text)
{
    tkui_widget *node;
    char caption[128];
    for (node = window; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        if (node->state.kind == kind && tkui_get_text_utf8(node, caption, sizeof(caption)) &&
            !strcmp(caption, text))
        {
            return node;
        }
    }
    return NULL;
}

/**
 * @brief Opens the component in ScrollView and clicks through the current SDL queue.
 * @param window A live window with calculated bounds, not NULL.
 * @param target A live component of the same window, not NULL.
 * @return Returns nothing; the system focus and cursor are not moved.
 */
static void click(tkui_window *window, tkui_widget *target)
{
    SDL_Event event = { 0 };
    tkui_widget *ancestor;
    void *native = NULL;
    CHECK(target);
    if (!target)
    {
        event.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&event);
        return;
    }
    for (ancestor = target->state.parent; ancestor; ancestor = ancestor->state.parent)
    {
        if (ancestor->state.kind == TKUI_SCROLL_VIEW)
        {
            CHECK(tkui_scroll_view_scroll_into_view(ancestor, target) == TKUI_OK);
        }
    }
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID((SDL_Window *)native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = (target->state.layout_bounds.left + target->state.layout_bounds.right) * 0.5f *
                     window->size.width / window->size.pixel_width;
    event.button.y = (target->state.layout_bounds.top + target->state.layout_bounds.bottom) * 0.5f *
                     window->size.height / window->size.pixel_height;
    CHECK(event.button.x >= 0 && event.button.x < window->size.width);
    CHECK(event.button.y >= 0 && event.button.y < window->size.height);
    CHECK(SDL_PushEvent(&event));
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Changes color via TEXT and confirms real Enter without replacing IME keys.
 * @param window Live dialog, not NULL.
 * @param color Live EditLine color of the same window, not NULL.
 * @return Returns nothing; commands are sent only to the SDL's own queue.
 */
static void enter_color(tkui_window *window, tkui_widget *color)
{
    SDL_Event event = { 0 };
    void *native = NULL;
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    tkui_focus(color);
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
    event.text.text = "#d24A78";
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = SDL_GetWindowID((SDL_Window *)native);
    event.key.key = SDLK_RETURN;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Checks preview after the actual change of the drawing flag.
 * @param window A held live dialog, not NULL.
 * @param large A non-zero value checks 96 DIPs instead of 21 DIPs.
 * @param high_contrast A non-zero value temporarily enables the system contrast theme.
 * @return Returns nothing; compares the full and partial frame with the selected font.
 */
static void check_preview(tkui_window *window, int large, int high_contrast)
{
    tkui_widget *preview = find_text(window, TKUI_LABEL, "Aa Жж gyp 0123 — sample");
    tkui_style style;
    tkui_sdl_app_sdk_guard guard;
    SDL_Surface *surface;
    void *native = NULL;
    tkui_core_rect clip = { 17, 31, 233, 197 };
    tkui_app *app = window->state.app;
    tkui_theme previous = app->state.effective_theme;
    int previous_contrast = app->state.high_contrast;
    CHECK(preview);
    if (!preview)
    {
        return;
    }
    style = tkui_get_style(preview);
    CHECK(style.font_size == (large ? 96 : 21) && style.font_weight == (large ? 400 : 700));
    CHECK(style.font_italic == !large && style.font_underline && style.font_strikeout == !large);
    CHECK(style.text == (large ? 0u : 0xd24a78u));
    CHECK(tkui_color_contrast(style.text, style.background) >= 4.5);
    if (large)
    {
        tkui_widget *ancestor;
        for (ancestor = preview->state.parent; ancestor; ancestor = ancestor->state.parent)
        {
            if (ancestor->state.kind == TKUI_SCROLL_VIEW)
            {
                CHECK(tkui_scroll_view_scroll_into_view(ancestor, preview) == TKUI_OK);
            }
        }
        CHECK(preview->state.layout_bounds.bottom - preview->state.layout_bounds.top >=
              96 * window->size.display_scale);
    }
    if (high_contrast)
    {
        tkui_theme_high_contrast(&app->state.effective_theme);
        app->state.effective_theme.background = 0;
        app->state.effective_theme.surface = 0;
        app->state.effective_theme.text = 0xffffff;
        app->state.high_contrast = 1;
    }
    guard = tkui_sdl_app_sdk_enter(window->state.app);
    if (high_contrast)
    {
        CHECK(tkui_sdl_app_text_stage(window, &app->state.effective_theme, 1) == TKUI_OK);
        tkui_sdl_app_text_finish(window, 1);
        CHECK(tkui_sdl_app_layout_window(window) == TKUI_OK);
    }
    CHECK(tkui_sdl_canvas_invalidate(window->canvas, NULL) == TKUI_SDL_OK);
    CHECK(tkui_sdl_canvas_render(window->canvas,
                                 window->state.app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 window) == TKUI_SDL_OK);
    CHECK(tkui_sdl_window_native_handle(window->native, &native) == TKUI_SDL_OK);
    surface = SDL_GetWindowSurface((SDL_Window *)native);
    CHECK(surface);
    if (surface)
    {
        if (high_contrast)
        {
            int x, y, colored = 0;
            int left = preview->state.layout_bounds.left + 4;
            int right = preview->state.layout_bounds.right - 4;
            int top = preview->state.layout_bounds.top + 4;
            int bottom = preview->state.layout_bounds.bottom - 4;
            if (right > surface->w)
            {
                right = surface->w;
            }
            if (bottom > surface->h)
            {
                bottom = surface->h;
            }
            for (y = top; y >= 0 && y < bottom; ++y)
            {
                for (x = left; x >= 0 && x < right; ++x)
                {
                    Uint8 red = 0, green = 0, blue = 0, alpha = 0;
                    CHECK(SDL_ReadSurfacePixel(surface, x, y, &red, &green, &blue, &alpha));
                    colored |= red != green || green != blue;
                }
            }
            /* The selected purple TEXT should not pass through the system black and white HC. */
            CHECK(!colored);
        }
        size_t size = (size_t)surface->pitch * surface->h;
        void *copy = SDL_malloc(size);
        CHECK(copy);
        if (copy)
        {
            memcpy(copy, surface->pixels, size);
            CHECK(tkui_sdl_canvas_invalidate(window->canvas, &clip) == TKUI_SDL_OK);
            CHECK(tkui_sdl_canvas_render(window->canvas,
                                         window->state.app->state.effective_theme.background,
                                         tkui_sdl_app_text_draw,
                                         window) == TKUI_SDL_OK);
            CHECK(!memcmp(copy, surface->pixels, size));
            SDL_free(copy);
        }
        if (SDL_getenv("TACTIK_FONT_PREVIEW"))
        {
            CHECK(SDL_SaveBMP(surface, SDL_getenv("TACTIK_FONT_PREVIEW")));
        }
    }
    tkui_sdl_app_sdk_leave(window->state.app, guard);
    if (high_contrast)
    {
        app->state.effective_theme = previous;
        app->state.high_contrast = previous_contrast;
        guard = tkui_sdl_app_sdk_enter(app);
        CHECK(tkui_sdl_app_text_stage(window, &previous, previous_contrast) == TKUI_OK);
        tkui_sdl_app_text_finish(window, 1);
        CHECK(tkui_sdl_app_layout_window(window) == TKUI_OK);
        tkui_sdl_app_sdk_leave(app, guard);
    }
}

/**
 * @brief Changes the dialog's own fields and puts its buttons in the real router.
 * @param event Borrowed CLOSE peer, not NULL; canceling.
 * @param context Borrowing font_case before the application is destroyed, not NULL.
 * @return Returns nothing; checks selection, draft, OOM, and owner closure.
 */
static void receive(tkui_event_utf8 *event, void *context)
{
    font_case *value = (font_case *)context;
    tkui_window *window = value->app->state.windows;
    tkui_widget *node, *family = NULL, *size = NULL, *weight = NULL, *color = NULL;
    if (event->type != TKUI_CLOSE)
    {
        return;
    }
    event->cancel = 1;
    ++value->calls;
    CHECK(window->text && !strcmp(window->text, "Choose font"));
    if (!window->text || strcmp(window->text, "Choose font"))
    {
        click(window, NULL);
        return;
    }
    CHECK(!tkui_get_enabled(value->owner));
    for (node = window; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        if (node->state.kind == TKUI_COMBO_BOX)
        {
            family = node;
        }
        else if (node->state.kind == TKUI_NUMBER_BOX)
        {
            if (!size)
            {
                size = node;
            }
            else
            {
                weight = node;
            }
        }
        else if (node->state.kind == TKUI_EDIT_LINE)
        {
            color = node;
        }
    }
    CHECK(family && size && weight && color);
    if (!family || !size || !weight || !color)
    {
        click(window, NULL);
        return;
    }
    if (value->action == 4 && value->calls == 2)
    {
        CHECK(tkui_set_text_utf8(color, "#000000") == TKUI_OK);
        CHECK(tkui_number_box_clear(size) == TKUI_OK);
        click(window, find_text(window, TKUI_BUTTON, "OK"));
        queue_close(value->peer);
        return;
    }
    if (value->calls > 1)
    {
        if (value->action == 1 || value->action == 6)
        {
            check_preview(window, value->action == 6, value->high_contrast);
        }
        click(window,
              find_text(
                  window, TKUI_BUTTON, value->action == 1 || value->action == 6 ? "OK" : "Cancel"));
        return;
    }
    if (value->action == 5)
    {
        tkui_window_destroy(value->owner);
        return;
    }
    if (value->action == 6)
    {
        CHECK(tkui_combo_box_set_current_index(family, 0) == TKUI_OK);
    }
    CHECK(tkui_get_text_utf8(family, value->expected, sizeof(value->expected)));
    if (value->action == 6)
    {
        char lower[TKUI_FONT_FAMILY_UTF8_CAPACITY];
        size_t index;
        memcpy(lower, value->expected, sizeof(lower));
        for (index = 0; lower[index]; ++index)
        {
            if (lower[index] >= 'A' && lower[index] <= 'Z')
            {
                lower[index] = (char)(lower[index] - 'A' + 'a');
            }
        }
        CHECK(tkui_set_text_utf8(family, lower) == TKUI_OK);
        CHECK(tkui_number_box_set_value(size, 96) == TKUI_OK);
        click(window, find_text(window, TKUI_CHECKBOX, "Underline"));
        queue_close(value->peer);
        return;
    }
    if (value->action == 1 || value->action == 7)
    {
        CHECK(tkui_number_box_set_value(size, 21.4) == TKUI_OK);
        CHECK(tkui_number_box_set_value(weight, 699.6) == TKUI_OK);
        tkui_set_checked(find_text(window, TKUI_CHECKBOX, "Underline"), 1);
        tkui_set_checked(find_text(window, TKUI_CHECKBOX, "Strikeout"), 1);
        if (value->action == 7)
        {
            tkui_set_checked(find_text(window, TKUI_CHECKBOX, "Italic"), 1);
            enter_color(window, color);
            return;
        }
        CHECK(tkui_set_text_utf8(color, "#d24A78") == TKUI_OK);
        click(window, find_text(window, TKUI_CHECKBOX, "Italic"));
        queue_close(value->peer);
        return;
    }
    if (value->action == 2)
    {
        CHECK(tkui_number_box_set_value(size, 31) == TKUI_OK);
        tkui_test_fail_allocations_after(0);
    }
    if (value->action == 3)
    {
        CHECK(tkui_set_text_utf8(family, "Tactik Missing Family 123") == TKUI_OK);
    }
    if (value->action == 4)
    {
        CHECK(tkui_set_text_utf8(color, "#BADhex") == TKUI_OK);
    }
    click(window, find_text(window, TKUI_BUTTON, value->action == 0 ? "Cancel" : "OK"));
    if (value->action == 3 || value->action == 4)
    {
        queue_close(value->peer);
    }
}

/**
 * @brief Tests one script against both string APIs with an independent result.
 * @param action The receive action is in the range 0..7; 7 confirms the color by the keyboard.
 * @param classic A non-zero value is chosen by the wchar_t adapter.
 * @param preset Preset interface theme.
 * @param mode LIGHT or DARK.
 * @param high_contrast A non-zero value checks the system priority of the sample colors.
 * @return Returns nothing; checks all fields, cancels, and balances resources.
 */
static void test_dialog(
    int action, int classic, tkui_theme_preset preset, tkui_theme_mode mode, int high_contrast)
{
    size_t baseline = tkui_test_live_allocations();
    font_case value = { 0 };
    tkui_font_dialog_options_utf8 options = { 0 }, before;
    tkui_font_dialog_options wide = { 0 }, wide_before;
    tkui_dialog_result result;
    tkui_status status;
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return;
    }
    CHECK(tkui_app_set_preset(value.app, preset, mode) == TKUI_OK);
    if (action == 6)
    {
        tkui_theme theme = value.app->state.effective_theme;
        theme.font_size = 24;
        theme.spacing = 16;
        theme.control_height = 48;
        CHECK(tkui_app_set_theme(value.app, &theme) == TKUI_OK);
    }
    value.owner = tkui_window_create_utf8(value.app, "font owner", 180, 120);
    value.peer = tkui_window_create_utf8(value.app, "font peer", 180, 120);
    value.action = action;
    value.high_contrast = high_contrast;
    before = options;
    wide_before = wide;
    CHECK(value.owner && value.peer);
    if (value.owner && value.peer)
    {
        CHECK(tkui_on_event_utf8(value.peer, receive, &value, NULL) == TKUI_OK);
        tkui_window_show(value.owner);
        tkui_window_show(value.peer);
        queue_close(value.peer);
        result = classic ? tkui_font_dialog_show(value.app, value.owner, &wide)
                         : tkui_font_dialog_show_utf8(value.app, value.owner, &options);
        status = tkui_app_last_status(value.app);
        tkui_test_reset_allocations();
        CHECK(result == (action == 2 ? TKUI_DIALOG_NONE
                         : action == 0 || action == 3 || action == 4 || action == 5
                             ? TKUI_DIALOG_CANCEL
                             : TKUI_DIALOG_OK));
        CHECK(status == (action == 2 ? TKUI_ERROR_MEMORY : TKUI_OK));
        CHECK(value.calls == (action == 4 ? 3 : action == 1 || action == 3 || action == 6 ? 2 : 1));
        CHECK(!value.owner->dialog_blocked);
        if (result == TKUI_DIALOG_OK)
        {
            int changed = action == 1 || action == 7;
            int expected_size = value.app->state.effective_theme.font_size;
            if (action == 6)
            {
                expected_size = 96;
            }
            else if (changed)
            {
                expected_size = 21;
            }
            if (classic)
            {
                CHECK(tkui_wide_to_utf8(
                    wide.font_family, options.font_family, sizeof(options.font_family)));
                options.font_size = wide.font_size;
                options.font_weight = wide.font_weight;
                options.font_italic = wide.font_italic;
                options.font_underline = wide.font_underline;
                options.font_strikeout = wide.font_strikeout;
                options.color = wide.color;
            }
            CHECK(!strcmp(options.font_family, value.expected));
            CHECK(options.font_size == expected_size);
            CHECK(options.font_weight == (changed ? 700 : 400));
            CHECK(options.font_italic == changed);
            CHECK(options.font_underline == (changed || action == 6));
            CHECK(options.font_strikeout == changed);
            CHECK(options.color == (changed ? 0xd24a78u : 0u));
        }
        else
        {
            CHECK(!memcmp(&options, &before, sizeof(options)));
            CHECK(!memcmp(&wide, &wide_before, sizeof(wide)));
        }
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks for failures of different stages of the catalog and builds the scene without partial result.
 * @return Returns nothing; all options and owner availability are preserved, resources are released.
 */
static void test_creation_failures(void)
{
    static const size_t attempts[] = { 0, 1, 2, 4, 16, 64, 128, 256, 512, 1024, 2048, 4096 };
    size_t baseline = tkui_test_live_allocations(), index;
    font_case value = { 0 };
    tkui_font_dialog_options_utf8 options = { 0 }, before = { 0 };
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return;
    }
    value.owner = tkui_window_create_utf8(value.app, "OOM font owner", 180, 120);
    value.peer = tkui_window_create_utf8(value.app, "OOM font peer", 180, 120);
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
            result = tkui_font_dialog_show_utf8(value.app, value.owner, &options);
            status = tkui_app_last_status(value.app);
            tkui_test_reset_allocations();
            CHECK(result == TKUI_DIALOG_NONE || result == TKUI_DIALOG_CANCEL);
            CHECK(status == (result == TKUI_DIALOG_NONE ? TKUI_ERROR_MEMORY : TKUI_OK));
            CHECK(!memcmp(&options, &before, sizeof(options)));
            CHECK(!value.owner->dialog_blocked);
            SDL_FlushEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
        }
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
}
#endif

/**
 * @brief Tests the common UI and a separate minimal backend without directory/text.
 * @return Zero on success, one on failure; TUI is called only in the UI thread.
 */
int main(void)
{
    size_t baseline = tkui_test_live_allocations();
    test_arguments();
#ifdef TACTIK_FONT_DIALOG_TEST
    {
        int action, classic, preset, mode;
        for (classic = 0; classic < 2; ++classic)
        {
            for (action = 0; action < 8; ++action)
            {
                test_dialog(action, classic, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 0);
            }
        }
        for (preset = 0; preset < TKUI_THEME_PRESET_COUNT; ++preset)
        {
            for (mode = TKUI_THEME_MODE_LIGHT; mode <= TKUI_THEME_MODE_DARK; ++mode)
            {
                test_dialog(1, 0, (tkui_theme_preset)preset, (tkui_theme_mode)mode, 0);
            }
        }
        test_dialog(1, 0, TKUI_THEME_GOLD, TKUI_THEME_MODE_LIGHT, 1);
        test_creation_failures();
    }
#endif
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
