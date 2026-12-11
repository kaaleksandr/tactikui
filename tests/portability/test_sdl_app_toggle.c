/** @file test_sdl_app_toggle.c @brief Public SDL ToggleSwitch: captions, pixels, input and OOM. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_button_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int failures;

/** @brief The scene owns the app; handles are borrowed before app_destroy, callback can close the owner. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *toggle;
    SDL_Window *native;
    int changes, clicks, last, close_on_change;
} scene;

/** @brief Calculates the check once with the source row number. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Reports a violation without a dependency on NDEBUG.
 * @param condition Nonzero on success.
 * @param expression The borrowed test name; not NULL.
 * @param line The diagnostic line number.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s; SDL: %s\n", line, expression, SDL_GetError());
    }
}

/**
 * @brief Runs the current public event/render loop until the set quit.
 * @param value Live UI thread scene; not NULL, callback can close the window.
 * @return Returns nothing; checks for successful run.
 */
static void frame(scene *value)
{
    SDL_Event event = { 0 };
    event.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&event));
    CHECK(tkui_app_run(value->app) == 0);
}

/**
 * @brief Queues a synthetic key while keeping the fixture's logical focus.
 * @param value Live visible scene; not NULL.
 * @param key SDL keycode, including Space, Enter, Tab and arrows.
 * @param down Non-zero value for pressing, otherwise release.
 * @return No return value. SDL copies the queued events.
 */
static void key(scene *value, SDL_Keycode key, int down)
{
    SDL_Event event = { 0 };
    /* A pending desktop blur can cancel the synthetic press before the matching release. */
    SDL_PumpEvents();
    SDL_FlushEvent(SDL_EVENT_WINDOW_FOCUS_LOST);
    event.type = SDL_EVENT_WINDOW_FOCUS_GAINED;
    event.window.windowID = SDL_GetWindowID(value->native);
    CHECK(SDL_PushEvent(&event));
    memset(&event, 0, sizeof(event));
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = SDL_GetWindowID(value->native);
    event.key.key = key;
    CHECK(SDL_PushEvent(&event));
}

/**
 * @brief Places the pointer gesture over the caption or cancels it by releasing abroad.
 * @param value Live visible scene; not NULL.
 * @param widget The placed ToggleSwitch of the same window; not NULL.
 * @param cancel A non-zero value releases the pointer outside the window.
 * @return Nothing is returned; the next frame delivers both phases to the actual router.
 */
static void click(scene *value, tkui_widget *widget, int cancel)
{
    SDL_Event event = { 0 };
    int down;
    for (down = 1; down >= 0; --down)
    {
        event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button.windowID = SDL_GetWindowID(value->native);
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = (float)(!down && cancel ? -10 : widget->state.layout_bounds.right - 8) *
                         value->window->size.width / value->window->size.pixel_width;
        event.button.y = (float)(widget->state.layout_bounds.top + 10) *
                         value->window->size.height / value->window->size.pixel_height;
        CHECK(SDL_PushEvent(&event));
    }
}

/**
 * @brief Checks payload CHANGE and allows owner to be deleted from the handler.
 * @param event Borrowing snapshot before return; not NULL.
 * @param context Borrowed scene before app_destroy; not NULL.
 * @return Returns nothing; CLICK separately is considered as a violation of the option contract.
 */
static void changed(tkui_event_utf8 *event, void *context)
{
    scene *value = (scene *)context;
    if (event->type == TKUI_CLICK)
    {
        ++value->clicks;
    }
    if (event->type == TKUI_CHANGE)
    {
        CHECK(event->index == -1 && !event->text && !event->data);
        CHECK(value->app->state.dispatch_depth > 0);
        CHECK(event->value == event->source->state.checked);
        ++value->changes;
        value->last = event->value;
        if (value->close_on_change)
        {
            tkui_window_destroy(value->window);
            CHECK(value->window->state.dead && value->window->native);
        }
    }
}

/**
 * @brief Draws the actual SDL CPU surface and copies its pixels to an independent snapshot.
 * @param value Live visible scene with prepared fonts; not NULL.
 * @return The ARGB8888 array for free or NULL on error.
 */
static uint32_t *pixels(scene *value)
{
    SDL_Surface *surface;
    int width = value->window->size.pixel_width, height = value->window->size.pixel_height;
    uint32_t *result = (uint32_t *)malloc((size_t)width * height * sizeof(*result));
    CHECK(tkui_sdl_app_text_layout(value->window) == TKUI_OK);
    CHECK(tkui_sdl_canvas_render(value->window->canvas,
                                 value->app->state.effective_theme.background,
                                 tkui_sdl_app_text_draw,
                                 value->window) == TKUI_SDL_OK);
    surface = SDL_GetWindowSurface(value->native);
    CHECK(result && surface && surface->w == width && surface->h == height);
    if (!result || !surface || !SDL_LockSurface(surface))
    {
        free(result);
        return NULL;
    }
    CHECK(SDL_ConvertPixels(width,
                            height,
                            surface->format,
                            surface->pixels,
                            surface->pitch,
                            SDL_PIXELFORMAT_ARGB8888,
                            result,
                            width * 4));
    SDL_UnlockSurface(surface);
    return result;
}

/**
 * @brief Checks default/Unicode captions, silent setters and buffer contracts.
 * @param value Live scene with ToggleSwitch; not NULL.
 * @return Returns nothing; the state is returned to Off, no CHANGE is created.
 */
static void properties(scene *value)
{
    char text[64] = "unchanged";
    wchar_t wide[64];
    tkui_core_rect before;
    CHECK(tkui_get_kind(value->toggle) == TKUI_TOGGLE_SWITCH);
    CHECK(tkui_get_focus_policy(value->toggle) == TKUI_FOCUS_STRONG);
    CHECK(tkui_get_text_align(value->toggle) == TKUI_TEXT_LEFT);
    CHECK(tkui_toggle_switch_get_on_content_utf8(value->toggle, text, sizeof(text)) == 3);
    CHECK(!strcmp(text, "On"));
    CHECK(tkui_toggle_switch_get_off_content(value->toggle, wide, 64) == 4);
    CHECK(!wcscmp(wide, L"Off"));
    CHECK(tkui_toggle_switch_set_on_content(value->toggle, L"A\u0416") == TKUI_OK);
    CHECK(tkui_toggle_switch_set_off_content_utf8(value->toggle, "Agy") == TKUI_OK);
    CHECK(tkui_toggle_switch_get_on_content_utf8(value->toggle, text, sizeof(text)) == 4);
    CHECK(!strcmp(text, "A\xd0\x96"));
    CHECK(tkui_toggle_switch_get_on_content(value->toggle, wide, 64) == 3);
    CHECK(!wcscmp(wide, L"A\u0416"));
    memcpy(text, "unchanged", sizeof("unchanged"));
    CHECK(tkui_toggle_switch_get_off_content_utf8(value->toggle, text, 1) == 4);
    CHECK(!strcmp(text, "unchanged"));
    CHECK(tkui_toggle_switch_set_on_content_utf8(value->toggle, "\xc0\xaf") == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_toggle_switch_set_on_content_utf8(value->toggle, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_toggle_switch_set_is_on(value->window, 1) == TKUI_ERROR_ARGUMENT);
    before = value->toggle->state.layout_bounds;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_toggle_switch_set_is_on(value->toggle, 1) == TKUI_OK);
    CHECK(tkui_toggle_switch_get_is_on(value->toggle) && tkui_get_checked(value->toggle));
    tkui_set_checked(value->toggle, 0);
    CHECK(!tkui_toggle_switch_get_is_on(value->toggle));
    CHECK(tkui_toggle_switch_get_off_content_utf8(value->toggle, NULL, 0) == 4);
    tkui_test_reset_allocations();
    CHECK(!memcmp(&before, &value->toggle->state.layout_bounds, sizeof(before)));
    CHECK(value->changes == 0);
}

/**
 * @brief Checks every factory failure and three captions, including geometry and live allocations.
 * @param value Live scene with ToggleSwitch; not NULL.
 * @return Returns nothing; hooks are dropped and all temporary windows are closed.
 */
static void transactions(scene *value)
{
    int attempt, succeeded = 0, role;
    for (attempt = 0; attempt < 96 && !succeeded; ++attempt)
    {
        tkui_window *window = tkui_window_create_utf8(value->app, "toggle OOM", 120, 100);
        size_t baseline = tkui_test_live_allocations();
        tkui_widget_id id = value->app->state.last_widget_id;
        tkui_widget *created;
        tkui_test_fail_allocations_after(attempt);
        created = tkui_toggle_switch_utf8(window, "A");
        tkui_test_reset_allocations();
        if (!created)
        {
            CHECK(tkui_app_last_status(value->app) == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(value->app->state.last_widget_id == id);
            CHECK(!tkui_window_root(window)->state.first_child);
        }
        else
        {
            succeeded = 1;
        }
        tkui_window_destroy(window);
    }
    CHECK(succeeded);
    for (role = 0; role < 3; ++role)
    {
        succeeded = 0;
        CHECK(tkui_set_text_utf8(value->toggle, "A") == TKUI_OK);
        CHECK(tkui_toggle_switch_set_off_content_utf8(value->toggle, "A") == TKUI_OK);
        CHECK(tkui_toggle_switch_set_on_content_utf8(value->toggle, "A") == TKUI_OK);
        for (attempt = 0; attempt < 48 && !succeeded; ++attempt)
        {
            char text[16];
            size_t baseline = tkui_test_live_allocations();
            tkui_toggle_layout_input before = value->toggle->button->toggle_input;
            tkui_status status;
            tkui_test_fail_allocations_after(attempt);
            status = role == 0   ? tkui_set_text_utf8(value->toggle, "AA")
                     : role == 1 ? tkui_toggle_switch_set_off_content_utf8(value->toggle, "AA")
                                 : tkui_toggle_switch_set_on_content_utf8(value->toggle, "AA");
            tkui_test_reset_allocations();
            if (status != TKUI_OK)
            {
                CHECK(status == TKUI_ERROR_MEMORY);
                CHECK(tkui_test_live_allocations() == baseline);
                CHECK(!memcmp(&before, &value->toggle->button->toggle_input, sizeof(before)));
                CHECK((role == 0   ? tkui_get_text_utf8(value->toggle, text, sizeof(text))
                       : role == 1 ? tkui_toggle_switch_get_off_content_utf8(
                                         value->toggle, text, sizeof(text))
                                   : tkui_toggle_switch_get_on_content_utf8(
                                         value->toggle, text, sizeof(text))) == 2);
                CHECK(!strcmp(text, "A"));
            }
            else
            {
                succeeded = 1;
            }
        }
        CHECK(succeeded);
    }
}

/**
 * @brief Checks the font/style transaction for all three captions on each TUI OOM.
 * @param value Live scene with ToggleSwitch; not NULL.
 * @return Returns nothing; the old three views and geometry are retained on each failure.
 */
static void style_transactions(scene *value)
{
    tkui_style style = { 0 };
    int attempt, succeeded = 0;
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    style.font_size = 21;
    style.padding = 7;
    for (attempt = 0; attempt < 96 && !succeeded; ++attempt)
    {
        tkui_sdl_app_button *button = value->toggle->button;
        tkui_caption_view *header = button->view;
        tkui_caption_view *off = button->toggle_content[0]->view;
        tkui_caption_view *on = button->toggle_content[1]->view;
        tkui_toggle_layout_input before = button->toggle_input;
        size_t baseline = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_set_style(value->toggle, &style);
        tkui_test_reset_allocations();
        if (status != TKUI_OK)
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(button->view == header && button->toggle_content[0]->view == off &&
                  button->toggle_content[1]->view == on);
            CHECK(!memcmp(&before, &button->toggle_input, sizeof(before)));
            CHECK(!button->pending_view && !button->toggle_content[0]->pending_view &&
                  !button->toggle_content[1]->pending_view);
        }
        else
        {
            succeeded = 1;
        }
    }
    CHECK(succeeded);
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->toggle, &style) == TKUI_OK);
}

/**
 * @brief Compares a compact full-text header/content with a high sample and a partial redraw.
 * @param value Visible scene without focus and hover/press; not NULL.
 * @param header A non-zero value includes the header row.
 * @return It returns nothing; the images are released, compact geometry remains.
 */
static void compact(scene *value, int header)
{
    tkui_sdl_app_button *button = value->toggle->button;
    tkui_layout layout = tkui_layout_default();
    tkui_toggle_placement tall_placement, small_placement;
    uint32_t *tall, *small, *partial;
    int width = value->window->size.pixel_width;
    int heights[2], unused, natural, role, x, y;
    int equal = 1;
    CHECK(tkui_set_text_utf8(value->toggle, header ? "A A\xcc\x81gy" : "") == TKUI_OK);
    CHECK(tkui_toggle_switch_set_off_content_utf8(value->toggle, "A A\xcc\x81gy") == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.height = 180;
    CHECK(tkui_set_layout(value->toggle, &layout) == TKUI_OK);
    CHECK(tkui_caption_view_measure(button->view, &unused, &heights[0]) == TKUI_OK);
    CHECK(tkui_caption_view_measure(button->toggle_content[0]->view, &unused, &heights[1]) ==
          TKUI_OK);
    CHECK(tkui_core_toggle_layout(&button->toggle_input, &tall_placement));
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    tall = pixels(value);
    natural = tkui_sdl_app_px(value->window,
                              TKUI_CORE_TOGGLE_TRACK_HEIGHT + 2 * TKUI_CORE_TOGGLE_FOCUS_MARGIN);
    if (natural < button->toggle_input.font_height)
    {
        natural = button->toggle_input.font_height;
    }
    if (header)
    {
        natural += button->toggle_input.font_height + button->toggle_input.header_gap;
    }
    layout.height = (int)((natural + 2) / value->window->size.display_scale) + 1;
    CHECK(tkui_set_layout(value->toggle, &layout) == TKUI_OK);
    CHECK(tkui_core_toggle_layout(&button->toggle_input, &small_placement));
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    small = pixels(value);
    if (tall && small)
    {
        for (role = header ? 0 : 1; role < 2; ++role)
        {
            tkui_core_rect large = role ? tall_placement.content : tall_placement.header;
            tkui_core_rect tight = role ? small_placement.content : small_placement.header;
            int large_top = large.top + (large.bottom - large.top - heights[role]) / 2;
            int tight_top = tight.top + (tight.bottom - tight.top - heights[role]) / 2;
            CHECK(tight_top >= tight.top && tight_top + heights[role] <= tight.bottom);
            for (y = 0; y < heights[role]; ++y)
            {
                for (x = tight.left; x < tight.right; ++x)
                {
                    equal &= tall[(size_t)(large_top + y) * width + x] ==
                             small[(size_t)(tight_top + y) * width + x];
                }
            }
        }
        CHECK(equal);
        small_placement.content.left =
            (small_placement.content.left + small_placement.content.right) / 2;
        CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, &small_placement.content) ==
              TKUI_SDL_OK);
        partial = pixels(value);
        CHECK(partial &&
              !memcmp(partial,
                      small,
                      (size_t)width * value->window->size.pixel_height * sizeof(*small)));
        free(partial);
    }
    free(tall);
    free(small);
}

/**
 * @brief Compares the colors and position of the real runner on several parts of the transition.
 * @param value Visible scene without focus and hover/press; not NULL.
 * @return Returns nothing; snapshot is released, logical state is not changed.
 */
static void palette_pixels(scene *value)
{
    tkui_toggle_appearance appearance;
    tkui_toggle_placement placement;
    tkui_sdl_app_button *button = value->toggle->button;
    int amount;
    appearance.theme = &value->app->state.effective_theme;
    appearance.style = &value->toggle->state.style;
    appearance.background = appearance.theme->background;
    appearance.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, value->toggle);
    appearance.high_contrast = value->app->state.high_contrast;
    appearance.invalid = value->toggle->state.validation.invalid;
    for (amount = 0; amount <= 255; amount += 85)
    {
        tkui_toggle_colors colors = tkui_core_toggle_colors(&appearance, amount, 0, 0);
        tkui_toggle_layout_input input = button->toggle_input;
        uint32_t *image;
        int x, y, width = value->window->size.pixel_width;
        input.on_amount = amount;
        value->toggle->state.toggle_motion.from = value->toggle->state.toggle_motion.target =
            amount;
        value->toggle->state.toggle_motion.duration = 0;
        CHECK(tkui_core_toggle_layout(&input, &placement));
        CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
        image = pixels(value);
        x = (placement.track.left + placement.track.right) / 2;
        y = placement.track.top;
        if (image)
        {
            CHECK((image[(size_t)y * width + x] & 0xffffffu) == colors.border);
            x = (placement.thumb.left + placement.thumb.right) / 2;
            y = (placement.thumb.top + placement.thumb.bottom) / 2;
            CHECK((image[(size_t)y * width + x] & 0xffffffu) == colors.thumb);
        }
        free(image);
    }
}

/**
 * @brief Checks all themes, disabled/style/HC/validation and compact text at two DPI.
 * @param value Live visible scene; not NULL.
 * @return Returns nothing; font/style/scale and current state are returned to normal mode.
 */
static void rendering(scene *value)
{
    tkui_style style = { 0 };
    tkui_layout layout = tkui_layout_default();
    const int sizes[] = { 12, 21, 37 }, paddings[] = { 0, 7, 100 };
    float original_scale = value->window->size.display_scale;
    int preset, dark, enabled, scale, alignment, header;
    size_t size, padding;
    value->window->input.focused = 0;
    /* The palette is waiting for idle; the actual SHOWN may already have pointed to the track. */
    CHECK(tkui_sdl_input_cancel_gestures(&value->window->input) == TKUI_SDL_OK);
    value->window->input.pointer_valid = 0;
    CHECK(tkui_sdl_input_refresh(&value->window->input) == TKUI_SDL_OK);
    tkui_sdl_app_motion_reset(value->window);
    layout.width = TKUI_FILL;
    layout.height = 100;
    CHECK(tkui_set_layout(value->toggle, &layout) == TKUI_OK);
    for (preset = TKUI_THEME_GOLD; preset < TKUI_THEME_PRESET_COUNT; ++preset)
    {
        for (dark = 0; dark < 2; ++dark)
        {
            CHECK(tkui_app_set_preset(value->app,
                                      (tkui_theme_preset)preset,
                                      dark ? TKUI_THEME_MODE_DARK : TKUI_THEME_MODE_LIGHT) ==
                  TKUI_OK);
            for (enabled = 0; enabled < 2; ++enabled)
            {
                tkui_set_enabled(value->toggle, enabled);
                palette_pixels(value);
            }
        }
    }
    tkui_set_enabled(value->toggle, 1);
    style.override_mask = TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER | TKUI_STYLE_TEXT;
    style.background = 0x203040;
    style.border = 0x708090;
    style.text = 0xa0b0c0;
    CHECK(tkui_set_style(value->toggle, &style) == TKUI_OK);
    palette_pixels(value);
    value->toggle->state.validation.invalid = 1;
    palette_pixels(value);
    value->app->state.high_contrast = 1;
    palette_pixels(value);
    value->app->state.high_contrast = value->toggle->state.validation.invalid = 0;
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING;
    for (scale = 0; scale < 2; ++scale)
    {
        tkui_status status;
        value->window->size.display_scale = original_scale * (scale ? 1.5f : 1.0f);
        status = tkui_sdl_app_text_stage(value->window, &value->app->state.effective_theme, 0);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_text_layout(value->window);
        }
        CHECK(status == TKUI_OK);
        tkui_sdl_app_text_finish(value->window, status == TKUI_OK);
        tkui_sdl_app_motion_reset(value->window);
        for (size = 0; size < sizeof(sizes) / sizeof(sizes[0]); ++size)
        {
            style.font_size = sizes[size];
            for (padding = 0; padding < sizeof(paddings) / sizeof(paddings[0]); ++padding)
            {
                style.padding = paddings[padding];
                CHECK(tkui_set_style(value->toggle, &style) == TKUI_OK);
                for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
                {
                    CHECK(tkui_set_text_align(value->toggle, (tkui_text_align)alignment) ==
                          TKUI_OK);
                    for (header = 0; header < 2; ++header)
                    {
                        compact(value, header);
                    }
                }
            }
        }
    }
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->toggle, &style) == TKUI_OK);
    tkui_window_update_layout(value->window);
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Checks the runner's turn, 180ms and removal of deadlines at hide/HC.
 * @param value Live visible scene; not NULL.
 * @return Returns nothing; the movement policy is restored, the choice is Off.
 */
static void motion(scene *value)
{
    tkui_widget *widget = value->toggle;
    int animate = value->app->state.animate_controls;
    int fraction;
    uint64_t deadline = UINT64_MAX;
    value->app->state.animate_controls = 1;
    tkui_set_checked(widget, 0);
    tkui_sdl_app_motion_reset(value->window);
    widget->state.checked = 1;
    CHECK(tkui_sdl_app_motion_update(widget, 1000));
    CHECK(widget->state.toggle_motion.duration == TKUI_TOGGLE_DURATION_MS);
    fraction = tkui_motion_sample(&widget->state.toggle_motion, 1060);
    CHECK(fraction > 0 && fraction < 255);
    widget->state.checked = 0;
    CHECK(tkui_sdl_app_motion_update(widget, 1060));
    CHECK(widget->state.toggle_motion.from == fraction && !widget->state.toggle_motion.target);
    CHECK(tkui_sdl_app_motion_frame(value->window, 1060, &deadline) == TKUI_OK);
    CHECK(deadline > 1060 && deadline <= 1075);
    deadline = UINT64_MAX;
    CHECK(tkui_sdl_app_motion_frame(value->window, 1400, &deadline) == TKUI_OK);
    CHECK(deadline == UINT64_MAX);
    tkui_set_checked(widget, 1);
    tkui_set_visible(widget, 0);
    CHECK(!widget->state.toggle_motion.duration && widget->state.toggle_motion.target == 255);
    tkui_set_visible(widget, 1);
    tkui_set_checked(widget, 0);
    value->app->state.high_contrast = 1;
    CHECK(!tkui_sdl_app_motion_update(widget, 1500) && !widget->state.toggle_motion.duration);
    value->app->state.high_contrast = 0;
    value->app->state.animate_controls = animate;
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Tests the early UI-thread guard of new public operations from the SDL worker.
 * @param context Borrowed scene before SDL_WaitThread; not NULL.
 * @return 0; assertions are passed through the common failures after join.
 */
static int SDLCALL worker(void *context)
{
    scene *value = (scene *)context;
    CHECK(!tkui_toggle_switch_utf8(value->window, "bad thread"));
    CHECK(tkui_toggle_switch_set_is_on(value->toggle, 1) == TKUI_ERROR_THREAD);
    CHECK(!tkui_toggle_switch_get_is_on(value->toggle));
    CHECK(tkui_toggle_switch_set_on_content_utf8(value->toggle, "bad") == TKUI_ERROR_THREAD);
    CHECK(!tkui_toggle_switch_get_off_content_utf8(value->toggle, NULL, 0));
    return 0;
}

/**
 * @brief Checks Space release, Enter, mouse cancel, disabled and close from CHANGE.
 * @param value Live visible scene; not NULL.
 * @return Returns nothing; the window is destroyed by the handler at the end without CLICK.
 */
static void input(scene *value)
{
    int before;
    tkui_set_checked(value->toggle, 0);
    tkui_focus(value->toggle);
    key(value, SDLK_SPACE, 1);
    frame(value);
    CHECK(!value->changes && !tkui_get_checked(value->toggle));
    key(value, SDLK_SPACE, 0);
    frame(value);
    CHECK(value->changes == 1 && value->last == 1 && tkui_get_checked(value->toggle));
    key(value, SDLK_RETURN, 1);
    key(value, SDLK_RETURN, 0);
    click(value, value->toggle, 1);
    frame(value);
    CHECK(value->changes == 1);
    click(value, value->toggle, 0);
    frame(value);
    CHECK(value->changes == 2 && !tkui_get_checked(value->toggle));
    before = value->changes;
    tkui_set_enabled(value->toggle, 0);
    click(value, value->toggle, 0);
    frame(value);
    CHECK(value->changes == before);
    tkui_set_enabled(value->toggle, 1);
    CHECK(tkui_toggle_switch_set_off_content_utf8(value->toggle, "") == TKUI_OK);
    CHECK(tkui_set_text_utf8(value->toggle, "") == TKUI_OK);
    value->close_on_change = 1;
    tkui_focus(value->toggle);
    key(value, SDLK_SPACE, 1);
    key(value, SDLK_SPACE, 0);
    frame(value);
    CHECK(value->window->state.dead && !value->window->native && !value->clicks);
}

/**
 * @brief Runs public SDL ToggleSwitch checks and monitors TUI leaks.
 * @return 0 on success, otherwise 1; app and SDL are released before return.
 */
int main(void)
{
    scene value = { 0 };
    SDL_Window **windows;
    SDL_Thread *thread;
    int count;
    size_t baseline = tkui_test_live_allocations();
    value.app = tkui_app_create();
    CHECK(value.app);
    if (!value.app)
    {
        return 1;
    }
    value.window = tkui_window_create_utf8(value.app, "public toggle", 600, 600);
    CHECK(value.window);
    value.toggle = tkui_toggle_switch(value.window, L"Header A");
    CHECK(value.toggle);
    windows = SDL_GetWindows(&count);
    value.native = windows && count == 1 ? windows[0] : NULL;
    SDL_free(windows);
    CHECK(value.native);
    if (value.toggle && value.native)
    {
        CHECK(tkui_on_event_utf8(value.toggle, changed, &value, NULL) == TKUI_OK);
        properties(&value);
        transactions(&value);
        style_transactions(&value);
        thread = SDL_CreateThread(worker, "toggle thread", &value);
        CHECK(thread);
        if (thread)
        {
            SDL_WaitThread(thread, NULL);
        }
        tkui_window_show(value.window);
        frame(&value);
        CHECK(SDL_SyncWindow(value.native));
        frame(&value);
        /* Pointing after SHOWN should not change the premises of idle palette snapshots. */
        {
            SDL_Event event = { 0 };
            event.type = SDL_EVENT_MOUSE_MOTION;
            event.motion.windowID = SDL_GetWindowID(value.native);
            event.motion.x = (float)(value.toggle->state.layout_bounds.left + 10) *
                             value.window->size.width / value.window->size.pixel_width;
            event.motion.y = (float)(value.toggle->state.layout_bounds.top + 10) *
                             value.window->size.height / value.window->size.pixel_height;
            CHECK(SDL_PushEvent(&event));
            frame(&value);
            CHECK(value.toggle->state.hover);
        }
        rendering(&value);
        motion(&value);
        input(&value);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
