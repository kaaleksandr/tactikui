/** @file test_sdl_app_choice.c @brief Public SDL Checkbox/Radio: input, pixels and transactions. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_button_internal.h"
#include "../tkui_test_hooks.h"
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

/** @brief Scene borrowings live until app_destroy; counters live longer callback. */
typedef struct scene
{
    tkui_app *app;
    tkui_window *window;
    tkui_widget *check, *first, *second, *other;
    SDL_Window *native;
    int changes, clicks, last, close_on_change;
} scene;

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

/** @brief Calculates the check exactly once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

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
 * @brief Sets the key to confirm the focus of the logical window.
 * @param value Live visible scene; not NULL.
 * @param key SDL keycode, including Space, Enter, Tab and arrows.
 * @param down Non-zero value for pressing, otherwise release.
 * @return Returns nothing; the event memory copies the SDL.
 */
static void key(scene *value, SDL_Keycode key, int down)
{
    SDL_Event event = { 0 };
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
 * @param widget Placed Checkbox/Radio of the same window; not NULL.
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
 * @brief Checks atomicity of factories, text setter and silent state setters at OOM.
 * @param value Live scene with flag; not NULL.
 * @return Returns nothing; TUI allocations and text are restored.
 */
static void transactions(scene *value)
{
    int kind, attempt, succeeded;
    for (kind = 0; kind < 2; ++kind)
    {
        succeeded = 0;
        for (attempt = 0; attempt < 32 && !succeeded; ++attempt)
        {
            tkui_window *window = tkui_window_create_utf8(value->app, "choice OOM", 100, 80);
            tkui_widget *created;
            size_t baseline = tkui_test_live_allocations();
            tkui_widget_id id = value->app->state.last_widget_id;
            tkui_test_fail_allocations_after(attempt);
            created = kind ? tkui_radio_button_utf8(window, "A") : tkui_checkbox_utf8(window, "A");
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
    }
    CHECK(tkui_set_text_utf8(value->check, "A") == TKUI_OK);
    succeeded = 0;
    for (attempt = 0; attempt < 32 && !succeeded; ++attempt)
    {
        size_t baseline = tkui_test_live_allocations();
        tkui_choice_placement previous = value->check->button->choice_layout;
        tkui_status status;
        char text[16];
        tkui_test_fail_allocations_after(attempt);
        status = tkui_set_text_utf8(value->check, "AA");
        tkui_test_reset_allocations();
        if (status != TKUI_OK)
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == baseline);
            CHECK(!memcmp(&previous, &value->check->button->choice_layout, sizeof(previous)));
            CHECK(tkui_get_text_utf8(value->check, text, sizeof(text)) == 2 && !strcmp(text, "A"));
        }
        else
        {
            succeeded = 1;
        }
    }
    CHECK(succeeded);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_checkbox_set_three_state(value->check, 1) == TKUI_OK);
    CHECK(tkui_checkbox_get_three_state(value->check));
    CHECK(tkui_checkbox_set_state(value->check, TKUI_INDETERMINATE) == TKUI_OK);
    CHECK(!tkui_get_checked(value->check));
    CHECK(tkui_checkbox_set_three_state(value->check, 0) == TKUI_OK);
    CHECK(tkui_checkbox_get_state(value->check) == TKUI_UNCHECKED);
    CHECK(tkui_checkbox_set_state(value->check, TKUI_INDETERMINATE) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_checkbox_set_state(value->first, TKUI_CHECKED) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_radio_button_set_group(value->first, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_radio_button_get_group(value->first) == 0);
    tkui_set_checked(value->first, 1);
    tkui_set_checked(value->second, 1);
    CHECK(!tkui_get_checked(value->first) && tkui_get_checked(value->second));
    tkui_test_reset_allocations();
    CHECK(value->changes == 0 && value->clicks == 0);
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
 * @brief Compares the semantic palette at the final rendered indicator coordinates.
 * @param value Live visible scene without hover/press; not NULL.
 * @param widget Placed Checkbox/Radio of this scene; not NULL.
 * @return Returns nothing; snapshot is released before return.
 */
static void palette_pixels(scene *value, tkui_widget *widget)
{
    tkui_choice_appearance appearance;
    tkui_choice_colors colors;
    tkui_core_rect box;
    uint32_t *image;
    int width = value->window->size.pixel_width;
    appearance.theme = &value->app->state.effective_theme;
    appearance.style = &widget->state.style;
    appearance.background = !value->app->state.high_contrast &&
                                    (widget->state.style.override_mask & TKUI_STYLE_BACKGROUND)
                                ? widget->state.style.background
                                : appearance.theme->background;
    appearance.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, widget);
    appearance.checked = widget->state.checked;
    appearance.high_contrast = value->app->state.high_contrast;
    appearance.invalid = widget->state.validation.invalid;
    colors = tkui_core_choice_colors(&appearance, 0, 0);
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    image = pixels(value);
    box = widget->button->choice_layout.indicator;
    if (image && box.right > box.left && box.bottom > box.top)
    {
        tkui_core_rect bounds = widget->state.layout_bounds;
        int cx = (box.left + box.right) / 2;
        int cy = (box.top + box.bottom) / 2;
        /* The caption must be on the same background as the palette has calculated the contrast for. */
        CHECK((image[(size_t)(bounds.bottom - 1) * width + bounds.right - 1] & 0xffffffu) ==
              appearance.background);
        CHECK((image[(size_t)box.top * width + cx] & 0xffffffu) == colors.border);
        if (widget->state.checked == TKUI_UNCHECKED)
        {
            CHECK((image[(size_t)cy * width + cx] & 0xffffffu) == colors.fill);
        }
    }
    free(image);
}

/**
 * @brief Checks full compact text with high sample and checks partial redraw.
 * @param value Live scene without hover/press/focus; not NULL.
 * @param widget Live Checkbox/Radio of this scene; not NULL.
 * @param padding Internal padding in DIP, including deliberately excessive.
 * @param alignment Horizontal alignment of the caption.
 * @return Returns nothing; both snapshots are released.
 */
static void compact(scene *value, tkui_widget *widget, int padding, tkui_text_align alignment)
{
    tkui_style style = { 0 };
    tkui_layout layout = tkui_layout_default();
    uint32_t *tall, *small, *partial;
    int text_width, text_height, tall_top, small_top, x, y;
    int width = value->window->size.pixel_width;
    tkui_core_rect text;
    style.override_mask = TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
    style.padding = padding;
    style.font_size = padding ? 21 : 12;
    CHECK(tkui_set_style(widget, &style) == TKUI_OK);
    CHECK(tkui_set_text_align(widget, alignment) == TKUI_OK);
    CHECK(tkui_set_text_utf8(widget, "A A\xcc\x81gy") == TKUI_OK);
    layout.width = TKUI_FILL;
    layout.height = 120;
    CHECK(tkui_set_layout(widget, &layout) == TKUI_OK);
    CHECK(tkui_caption_view_measure(widget->button->view, &text_width, &text_height) == TKUI_OK);
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    tall = pixels(value);
    text = widget->button->choice_layout.text;
    tall_top = text.top + (text.bottom - text.top - text_height) / 2;
    {
        int indicator =
            tkui_sdl_app_px(value->window, widget->state.kind == TKUI_CHECKBOX ? 16 : 18);
        int content_height = text_height > indicator ? text_height : indicator;
        /* Height preserves diameter: otherwise, the indicator adaptation will legitimately move text.left. */
        layout.height = (int)((content_height + 2) / value->window->size.display_scale) + 1;
    }
    CHECK(tkui_set_layout(widget, &layout) == TKUI_OK);
    CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, NULL) == TKUI_SDL_OK);
    small = pixels(value);
    text = widget->button->choice_layout.text;
    small_top = text.top + (text.bottom - text.top - text_height) / 2;
    CHECK(small_top >= widget->state.layout_bounds.top);
    CHECK(small_top + text_height <= widget->state.layout_bounds.bottom);
    if (tall && small)
    {
        int equal = 1;
        for (y = 0; y < text_height; ++y)
        {
            for (x = text.left; x < text.right; ++x)
            {
                equal &= tall[(size_t)(tall_top + y) * width + x] ==
                         small[(size_t)(small_top + y) * width + x];
            }
        }
        if (!equal)
        {
            fprintf(stderr,
                    "compact kind=%d padding=%d align=%d scale=%g text=%d top=%d/%d\n",
                    (int)widget->state.kind,
                    padding,
                    (int)alignment,
                    (double)value->window->size.display_scale,
                    text_height,
                    tall_top,
                    small_top);
        }
        CHECK(equal);
        text.left = (text.left + text.right) / 2;
        CHECK(tkui_sdl_canvas_invalidate(value->window->canvas, &text) == TKUI_SDL_OK);
        partial = pixels(value);
        CHECK(partial &&
              !memcmp(small,
                      partial,
                      (size_t)width * value->window->size.pixel_height * sizeof(*small)));
        free(partial);
    }
    free(tall);
    free(small);
}

/**
 * @brief Checks idle indicators of all presets, disabled, explicit style and HC.
 * @param value Live visible scene; not NULL, default hover compositor allowed.
 * @return Returns nothing; the system policy is restored by the subsequent run.
 */
static void rendering(scene *value)
{
    int preset, dark, state, enabled, kind, alignment, padding, scale;
    tkui_widget *widgets[] = { value->check, value->first };
    tkui_style style = { 0 };
    const int paddings[] = { 0, 7, 100 };
    float original_scale = value->window->size.display_scale;
    value->window->input.focused = 0;
    /* The images compare the idle palette; the window display might already point to the actual pointer. */
    CHECK(tkui_sdl_input_cancel_gestures(&value->window->input) == TKUI_SDL_OK);
    value->window->input.pointer_valid = 0;
    CHECK(tkui_sdl_input_refresh(&value->window->input) == TKUI_SDL_OK);
    tkui_sdl_app_motion_reset(value->window);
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
                for (state = TKUI_UNCHECKED; state <= TKUI_INDETERMINATE; ++state)
                {
                    CHECK(tkui_checkbox_set_three_state(value->check, 1) == TKUI_OK);
                    CHECK(tkui_checkbox_set_state(value->check, (tkui_check_state)state) ==
                          TKUI_OK);
                    tkui_set_checked(value->first, state != 0);
                    for (kind = 0; kind < 2; ++kind)
                    {
                        tkui_widget *widget = widgets[kind];
                        tkui_set_enabled(widget, enabled);
                        palette_pixels(value, widget);
                    }
                }
            }
        }
    }
    tkui_set_enabled(value->check, 1);
    tkui_set_enabled(value->first, 1);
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
        for (kind = 0; kind < 2; ++kind)
        {
            for (padding = 0; padding < 3; ++padding)
            {
                for (alignment = TKUI_TEXT_LEFT; alignment <= TKUI_TEXT_RIGHT; ++alignment)
                {
                    compact(value, widgets[kind], paddings[padding], (tkui_text_align)alignment);
                }
            }
        }
    }
    /* HC must ignore a deliberately conflicting user color. */
    style.override_mask = TKUI_STYLE_TEXT | TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER;
    style.text = style.background = style.border = 0xff00ffu;
    CHECK(tkui_set_style(value->check, &style) == TKUI_OK);
    palette_pixels(value, value->check);
    value->check->state.validation.invalid = 1;
    palette_pixels(value, value->check);
    value->app->state.high_contrast = 1;
    palette_pixels(value, value->check);
    value->check->state.validation.invalid = 0;
    value->app->state.high_contrast = 0;
    memset(&style, 0, sizeof(style));
    CHECK(tkui_set_style(value->check, &style) == TKUI_OK);
    CHECK(tkui_set_style(value->first, &style) == TKUI_OK);
    tkui_window_update_layout(value->window);
}

/**
 * @brief Checks for idle, turn-over, deadlines and no completed deadlines.
 * @param value Live visible scene; not NULL.
 * @return Returns nothing; animation policy and logic flags are restored.
 */
static void motion(scene *value)
{
    tkui_widget *widgets[] = { value->check, value->first };
    int animate = value->app->state.animate_controls;
    size_t index;
    value->app->state.animate_controls = 1;
    for (index = 0; index < sizeof(widgets) / sizeof(widgets[0]); ++index)
    {
        tkui_widget *widget = widgets[index];
        uint64_t deadline = UINT64_MAX;
        int fraction;
        /* Reset saves the current targets: the initial logical flags are set before it. */
        widget->state.hover = 0;
        widget->state.pressed = 0;
        tkui_sdl_app_motion_reset(value->window);
        widget->state.hover = 1;
        CHECK(tkui_sdl_app_motion_update(widget, 1000));
        CHECK(widget->state.hover_motion.duration == TKUI_HOVER_DURATION_MS);
        fraction = tkui_motion_sample(&widget->state.hover_motion, 1040);
        widget->state.hover = 0;
        CHECK(tkui_sdl_app_motion_update(widget, 1040));
        CHECK(widget->state.hover_motion.from == fraction);
        CHECK(tkui_sdl_app_motion_frame(value->window, 1040, &deadline) == TKUI_OK);
        CHECK(deadline > 1040 && deadline <= 1055);
        deadline = UINT64_MAX;
        CHECK(tkui_sdl_app_motion_frame(value->window, 1300, &deadline) == TKUI_OK);
        CHECK(deadline == UINT64_MAX);
        widget->state.pressed = 1;
        CHECK(tkui_sdl_app_motion_update(widget, 1400));
        CHECK(widget->state.press_motion.duration == TKUI_PRESS_DURATION_MS);
        tkui_set_enabled(widget, 0);
        CHECK(!widget->state.press_motion.duration && !widget->state.hover_motion.duration);
        tkui_set_enabled(widget, 1);
        widget->state.pressed = widget->state.hover = 0;
    }
    value->app->state.animate_controls = animate;
    tkui_sdl_app_motion_reset(value->window);
}

/**
 * @brief Checks the UI-thread guard for all new APIs from the current SDL worker.
 * @param context Borrowed scene before SDL_WaitThread; not NULL.
 * @return 0; assertions are passed over the common counter after join.
 */
static int SDLCALL worker(void *context)
{
    scene *value = (scene *)context;
    CHECK(!tkui_checkbox_utf8(value->window, "bad thread"));
    CHECK(!tkui_radio_button_utf8(value->window, "bad thread"));
    CHECK(tkui_checkbox_set_three_state(value->check, 1) == TKUI_ERROR_THREAD);
    CHECK(tkui_checkbox_set_state(value->check, TKUI_CHECKED) == TKUI_ERROR_THREAD);
    CHECK(!tkui_checkbox_get_three_state(value->check));
    CHECK(tkui_checkbox_get_state(value->check) == TKUI_UNCHECKED);
    CHECK(tkui_radio_button_set_group(value->first, 1) == TKUI_ERROR_THREAD);
    CHECK(tkui_radio_button_get_group(value->first) == 0);
    return 0;
}

/**
 * @brief Checks user input, grouping, wrap arrows and closing from CHANGE.
 * @param value Live visible scene; not NULL.
 * @return Returns nothing; at the end the window is destroyed by the handler.
 */
static void input(scene *value)
{
    int before;
    tkui_layout layout = tkui_layout_default();
    tkui_widget *widgets[] = { value->check, value->first, value->second, value->other };
    size_t i;
    for (i = 0; i < sizeof(widgets) / sizeof(widgets[0]); ++i)
    {
        layout.height = 40;
        layout.width = TKUI_FILL;
        CHECK(tkui_set_layout(widgets[i], &layout) == TKUI_OK);
    }
    CHECK(tkui_checkbox_set_three_state(value->check, 1) == TKUI_OK);
    tkui_set_checked(value->check, 0);
    tkui_set_checked(value->second, 1);
    tkui_focus(value->check);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    for (i = 0; i < 3; ++i)
    {
        before = value->changes;
        key(value, SDLK_SPACE, 1);
        frame(value);
        CHECK(value->changes == before);
        key(value, SDLK_SPACE, 0);
        frame(value);
        CHECK(value->changes == before + 1);
        CHECK(value->last == (int)((i + 1) % 3));
    }
    before = value->changes;
    key(value, SDLK_RETURN, 1);
    key(value, SDLK_RETURN, 0);
    click(value, value->check, 1);
    frame(value);
    CHECK(value->changes == before);
    click(value, value->check, 0);
    frame(value);
    CHECK(value->changes == before + 1 && tkui_get_checked(value->check));
    tkui_focus(value->check);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    key(value, SDLK_TAB, 1);
    key(value, SDLK_TAB, 0);
    frame(value);
    CHECK(value->window->input.focused == value->second->state.id);
    key(value, SDLK_RIGHT, 1);
    key(value, SDLK_RIGHT, 0);
    frame(value);
    CHECK(tkui_get_checked(value->first) && !tkui_get_checked(value->second));
    CHECK(value->window->input.focused == value->first->state.id);
    before = value->changes;
    click(value, value->first, 0);
    frame(value);
    CHECK(value->changes == before);
    tkui_set_enabled(value->second, 0);
    key(value, SDLK_RIGHT, 1);
    key(value, SDLK_RIGHT, 0);
    frame(value);
    CHECK(tkui_get_checked(value->first) && value->changes == before);
    tkui_set_enabled(value->second, 1);
    CHECK(tkui_radio_button_set_group(value->first, 42) == TKUI_OK);
    CHECK(tkui_radio_button_set_group(value->other, 42) == TKUI_OK);
    tkui_set_checked(value->other, 1);
    CHECK(!tkui_get_checked(value->first) && tkui_get_checked(value->other));
    CHECK(value->changes == before);
    tkui_focus(value->check);
    CHECK(tkui_app_last_status(value->app) == TKUI_OK);
    value->close_on_change = 1;
    key(value, SDLK_SPACE, 1);
    key(value, SDLK_SPACE, 0);
    frame(value);
    CHECK(value->window->state.dead && !value->window->native);
    CHECK(!value->clicks);
}

/**
 * @brief Checks Checkbox/Radio, guidance immediately after display and no TUI leaks.
 * @return 0 on success; otherwise 1, the application and SDL are released.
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
    value.window = tkui_window_create_utf8(value.app, "public choices", 600, 500);
    CHECK(value.window);
    value.check = tkui_checkbox_utf8(value.window, "A");
    value.first = tkui_radio_button(value.window, L"First A");
    value.second = tkui_radio_button_utf8(value.window, "Second A");
    value.other = tkui_radio_button_utf8(tkui_row_layout(value.window), "Other A");
    CHECK(value.check && value.first && value.second && value.other);
    windows = SDL_GetWindows(&count);
    if (windows && count == 1)
    {
        value.native = windows[0];
    }
    SDL_free(windows);
    CHECK(value.native);
    if (value.check && value.first && value.second && value.other && value.native)
    {
        CHECK(tkui_get_text_align(value.check) == TKUI_TEXT_LEFT);
        CHECK(tkui_get_focus_policy(value.first) == TKUI_FOCUS_STRONG);
        CHECK(tkui_on_event_utf8(value.check, changed, &value, NULL) == TKUI_OK);
        CHECK(tkui_on_event_utf8(value.first, changed, &value, NULL) == TKUI_OK);
        CHECK(tkui_on_event_utf8(value.second, changed, &value, NULL) == TKUI_OK);
        transactions(&value);
        thread = SDL_CreateThread(worker, "choice thread", &value);
        CHECK(thread);
        if (thread)
        {
            SDL_WaitThread(thread, NULL);
        }
        tkui_window_show(value.window);
        frame(&value);
        /* The first software surface on Wayland changes the mapping; complete HIDDEN/SHOWN before input. */
        CHECK(SDL_SyncWindow(value.native));
        frame(&value);
        /* Play the prompt that the compositor can deliver immediately after SHOWN. */
        {
            SDL_Event event = { 0 };
            event.type = SDL_EVENT_MOUSE_MOTION;
            event.motion.windowID = SDL_GetWindowID(value.native);
            event.motion.x = (float)(value.check->state.layout_bounds.left + 10) *
                             value.window->size.width / value.window->size.pixel_width;
            event.motion.y = (float)(value.check->state.layout_bounds.top + 10) *
                             value.window->size.height / value.window->size.pixel_height;
            CHECK(SDL_PushEvent(&event));
            frame(&value);
            CHECK(value.check->state.hover);
        }
        rendering(&value);
        motion(&value);
        input(&value);
    }
    tkui_app_destroy(value.app);
    CHECK(tkui_test_live_allocations() == baseline);
    return failures ? 1 : 0;
}
