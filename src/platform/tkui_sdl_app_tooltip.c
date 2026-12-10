/** @file tkui_sdl_app_tooltip.c @brief UTF-8 hints, readonly popup and hover deadline without timers. */
#include "tkui_sdl_app_tooltip_internal.h"
#include <tactik/tkui_unicode.h>
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_theme.h>
#include <SDL3/SDL.h>
#include <limits.h>

/**
 * @brief Converts SDK error without losing argument, stream, and memory difference.
 * @param status The result of the service operation.
 * @return Public status TUI; BUSY means an inadmissible nested transaction.
 */
static tkui_status tooltip_status(tkui_sdl_status status)
{
    switch (status)
    {
        case TKUI_SDL_OK:
            return TKUI_OK;
        case TKUI_SDL_ARGUMENT:
        case TKUI_SDL_BUSY:
            return TKUI_ERROR_ARGUMENT;
        case TKUI_SDL_MEMORY:
            return TKUI_ERROR_MEMORY;
        case TKUI_SDL_THREAD:
            return TKUI_ERROR_THREAD;
        default:
            return TKUI_ERROR_PLATFORM;
    }
}

/**
 * @brief Converts DIP indents into limited physical pixels of popup.
 * @param scale Positive end scale confirmed by SDK.
 * @param dip Non-negative size in DIP.
 * @return Rounded pixels 0..32767.
 */
static int tooltip_px(float scale, int dip)
{
    double value = (double)scale * dip;
    return value >= 32767 ? 32767 : (int)(value + 0.5);
}

/**
 * @brief Converts positive physical size to SDL units with rounding up.
 * @param pixels Positive physical size up to 32767.
 * @param physical Positive size of framebuffer along the corresponding axis.
 * @param logical Positive size of the SDL window along the same axis.
 * @return Size of 1..INT_MAX window units, the product is calculated in int64_t.
 */
static int tooltip_units(int pixels, int physical, int logical)
{
    int64_t units = ((int64_t)pixels * logical + physical - 1) / physical;
    return units > INT_MAX ? INT_MAX : units < 1 ? 1 : (int)units;
}

/**
 * @brief Measures readonly text by selected font and limits popup by framebuffer budget.
 * @param popup Panel with live current/pending font, not NULL.
 * @param size Verified geometry for scale and pixel density, not NULL.
 * @param width Mandatory output of positive SDL units.
 * @param height A separate output of positive SDL units is required.
 * @return OK or error text; outputs are published only after a successful measurement.
 */
static tkui_status tooltip_measure(tkui_sdl_app_tooltip *popup,
                                   const tkui_sdl_size *size,
                                   int *width,
                                   int *height)
{
    int natural = 0, high = 0;
    int padding = tooltip_px(size->display_scale, 8);
    int maximum = tooltip_px(size->display_scale, 360);
    if (size->pixel_width <= 0 || size->pixel_height <= 0 || size->width <= 0 || size->height <= 0)
    {
        return TKUI_ERROR_PLATFORM;
    }
    tkui_status status =
        tkui_sdl_app_label_measure(popup->label, 0, 0, TKUI_TEXT_ALIGN_LEFT, &natural);
    if (status != TKUI_OK)
    {
        return status;
    }
    natural = natural < maximum ? natural : maximum;
    natural = natural > 0 ? natural : 1;
    status = tkui_sdl_app_label_measure(popup->label, natural, 1, TKUI_TEXT_ALIGN_LEFT, &high);
    if (status != TKUI_OK)
    {
        return status;
    }
    natural = tkui_layout_extent_add(natural, 2 * padding);
    high = tkui_layout_extent_add(high, 2 * padding);
    maximum = tooltip_px(size->display_scale, 480);
    high = high < maximum ? high : maximum;
    if ((int64_t)natural * high > 16 * 1024 * 1024)
    {
        high = 16 * 1024 * 1024 / natural;
    }
    *width = tooltip_units(natural, size->pixel_width, size->width);
    *height = tooltip_units(high > 0 ? high : 1, size->pixel_height, size->height);
    return TKUI_OK;
}

/**
 * @brief Releases the canvas before the native window, and the font/view after the SDK release.
 * @param popup Custom panel or NULL; on success the pointer is invalid.
 * @return OK or SDK error; if failed, the remaining resources belong to the popup for retry.
 */
static tkui_status tooltip_destroy(tkui_sdl_app_tooltip *popup)
{
    tkui_status status;
    if (!popup)
    {
        return TKUI_OK;
    }
    status = tooltip_status(tkui_sdl_canvas_destroy(popup->canvas));
    if (status != TKUI_OK)
    {
        return status;
    }
    popup->canvas = NULL;
    status = tooltip_status(tkui_sdl_window_destroy(popup->native));
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_sdl_app_label_destroy(popup->label);
    tkui_free(popup);
    return TKUI_OK;
}

/**
 * @brief Cancels waiting for SDK destroy, retaining ownership on release failure.
 * @param window The UI thread window held under SDK guard, not NULL.
 * @return OK or SDK error; repeated pointer move will resolve new wait.
 */
static tkui_status tooltip_cancel(tkui_window *window)
{
    tkui_status status;
    window->tooltip_ready = 0;
    window->tooltip_target = 0;
    window->tooltip_since = 0;
    status = tooltip_destroy(window->tooltip_popup);
    if (status == TKUI_OK)
    {
        window->tooltip_popup = NULL;
    }
    return status;
}

/**
 * @brief Draws a readonly caption on a contrasting tooltip surface with a rounded border.
 * @param surface Borrowed framebuffer from dirty clip, not NULL.
 * @param context Custom ready panel, not NULL; callbacks are not called.
 * @return SDL_OK or PLATFORM when the finished drawing is broken.
 */
static tkui_sdl_status tooltip_draw(tkui_raster_surface *surface, void *context)
{
    tkui_sdl_app_tooltip *popup = (tkui_sdl_app_tooltip *)context;
    tkui_core_rect bounds = { 0, 0, popup->size.pixel_width, popup->size.pixel_height };
    const tkui_theme *theme = &popup->theme;
    int raised = !popup->high_contrast && theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC;
    tkui_color background =
        raised ? tkui_core_color_mix(theme->text, theme->surface, 32) : theme->surface;
    tkui_color border = raised ? tkui_core_color_mix(background, theme->border, 48) : theme->border;
    tkui_label_view_colors colors;
    colors.text = tkui_core_contrast_color(
        theme, popup->high_contrast, raised ? theme->background : theme->text, background, 4.5);
    colors.selection_background = theme->accent;
    colors.selection_text = theme->accent_text;
    if (!tkui_raster_theme_box(surface,
                               &bounds,
                               background,
                               border,
                               tooltip_px(popup->size.display_scale, theme->radius),
                               raised ? theme : NULL,
                               tooltip_px(popup->size.display_scale, 3),
                               TKUI_RELIEF_RAISED) ||
        tkui_label_view_draw(popup->label->view, surface, &colors, 0) != TKUI_OK)
    {
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Confirms the actual pixel size/scale popup and prepares the full text before drawing.
 * @param popup Custom panel with native/canvas/label, not NULL.
 * @return OK or error; uncommitted font/view rolls out without changing the current pair.
 */
static tkui_status tooltip_render(tkui_sdl_app_tooltip *popup)
{
    tkui_sdl_size size;
    tkui_core_rect bounds;
    int padding, staged = 0;
    tkui_status status = tooltip_status(tkui_sdl_window_size(popup->native, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (size.width <= 0 || size.height <= 0 || size.pixel_width <= 0 || size.pixel_height <= 0)
    {
        return TKUI_ERROR_PLATFORM;
    }
    if (size.display_scale != popup->size.display_scale)
    {
        int width, height;
        float scale = size.display_scale;
        staged = 1;
        status = tkui_sdl_app_label_stage(
            popup->label, &popup->theme, NULL, size.display_scale, popup->high_contrast);
        if (status == TKUI_OK)
        {
            status = tooltip_measure(popup, &size, &width, &height);
        }
        if (status == TKUI_OK && (size.width != width || size.height != height))
        {
            status = tooltip_status(tkui_sdl_window_resize(popup->native, width, height));
        }
        if (status == TKUI_OK)
        {
            status = tooltip_status(tkui_sdl_window_size(popup->native, &size));
        }
        if (status == TKUI_OK && size.display_scale != scale)
        {
            /* Unstable display selection rejects only the tooltip, keeping the main input. */
            status = TKUI_ERROR_PLATFORM;
        }
    }
    bounds.left = bounds.top = 0;
    bounds.right = size.pixel_width;
    bounds.bottom = size.pixel_height;
    padding = tooltip_px(size.display_scale, 8);
    if (status == TKUI_OK)
    {
        status = tkui_label_view_prepare(popup->label->pending_view ? popup->label->pending_view
                                                                    : popup->label->view,
                                         &bounds,
                                         padding,
                                         padding,
                                         TKUI_TEXT_ALIGN_LEFT,
                                         TKUI_LABEL_WRAP_UNICODE);
    }
    if (staged)
    {
        if (status == TKUI_OK)
        {
            tkui_sdl_app_label_commit(popup->label);
        }
        else
        {
            tkui_sdl_app_label_discard(popup->label);
        }
    }
    if (status == TKUI_OK)
    {
        popup->size = size;
        status = tooltip_status(
            tkui_sdl_canvas_render(popup->canvas, popup->theme.background, tooltip_draw, popup));
    }
    return status;
}

/**
 * @brief Creates a full independent panel before publishing without changing the logical focus owner.
 * @param window Live mapped window under SDK/lifetime guard, not NULL.
 * @param target A live source with a non-empty UTF-8 hint, not NULL; the text is copied by the Label model.
 * @return OK or error; the remaining possession after the destroy error is saved in the window.
 */
static tkui_status tooltip_show(tkui_window *window, const tkui_widget *target)
{
    tkui_app *app = window->state.app;
    tkui_sdl_app_tooltip *popup = (tkui_sdl_app_tooltip *)tkui_alloc(sizeof(*popup));
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_status status;
    int width = 0, height = 0, x, y;
    double anchor_x, anchor_y;
    if (!popup)
    {
        return TKUI_ERROR_MEMORY;
    }
    popup->theme = app->state.effective_theme;
    popup->high_contrast = app->state.high_contrast;
    popup->size = window->size;
    status = tkui_sdl_app_label_create(target->state.app->font_cache,
                                       target->tooltip,
                                       &popup->theme,
                                       NULL,
                                       popup->size.display_scale,
                                       popup->high_contrast,
                                       path && *path ? path : NULL,
                                       0,
                                       &popup->label);
    if (status == TKUI_OK)
    {
        status = tooltip_measure(popup, &window->size, &width, &height);
    }
    if (status == TKUI_OK)
    {
        anchor_x = window->tooltip_x + tooltip_units(tooltip_px(window->size.display_scale, 12),
                                                     window->size.pixel_width,
                                                     window->size.width);
        anchor_y = window->tooltip_y + tooltip_units(tooltip_px(window->size.display_scale, 20),
                                                     window->size.pixel_height,
                                                     window->size.height);
        x = anchor_x >= INT_MAX ? INT_MAX : anchor_x <= INT_MIN ? INT_MIN : (int)anchor_x;
        y = anchor_y >= INT_MAX ? INT_MAX : anchor_y <= INT_MIN ? INT_MIN : (int)anchor_y;
        status = tooltip_status(
            tkui_sdl_window_create_popup(window->native,
                                         x,
                                         y,
                                         width,
                                         height,
                                         TKUI_SDL_WINDOW_HIDDEN | TKUI_SDL_WINDOW_TOOLTIP,
                                         &popup->native));
    }
    if (status == TKUI_OK)
    {
        status = tooltip_status(tkui_sdl_canvas_create(popup->native, &popup->canvas));
    }
    if (status == TKUI_OK)
    {
        status = tooltip_render(popup);
    }
    if (status == TKUI_OK)
    {
        status = tooltip_status(tkui_sdl_window_show(popup->native, 1));
    }
    if (status == TKUI_OK)
    {
        status = tooltip_status(tkui_sdl_window_sync(popup->native));
    }
    if (status == TKUI_OK)
    {
        tkui_sdl_canvas_invalidate(popup->canvas, NULL);
        status = tooltip_render(popup);
    }
    if (status == TKUI_OK)
    {
        window->tooltip_popup = popup;
    }
    else
    {
        tkui_status cleanup = tooltip_destroy(popup);
        if (cleanup != TKUI_OK)
        {
            window->tooltip_popup = popup;
            return cleanup;
        }
    }
    return status;
}

/**
 * @brief Uses a single input clip, adding a readonly tooltip target without changing the router.
 * @param item Borrowed tree node, not NULL.
 * @param state Required output hit snapshot, not NULL.
 * @param context A live owner window, not NULL.
 * @return Returns nothing; interactive overlays keep the lower targets blocked.
 */
static void tooltip_hit_read(const void *item, tkui_core_hit_state *state, void *context)
{
    const tkui_widget *node = (const tkui_widget *)item;
    tkui_sdl_input_target target;
    tkui_sdl_app_input_read((void *)item, &target, context);
    *state = target.hit;
    state->target = node->tooltip && *node->tooltip;
    state->blocks_input |= state->target;
}

/**
 * @brief Checks the target's affiliation to the branch being modified without recursion.
 * @param target The borrowed found node is either NULL.
 * @param root Borrowed branch boundary, not NULL.
 * @return 1 for child/root, otherwise 0.
 */
static int tooltip_in_branch(const tkui_widget *target, const tkui_widget *root)
{
    for (; target; target = target->state.parent)
    {
        if (target == root)
        {
            return 1;
        }
    }
    return 0;
}
#endif

/**
 * @brief Closes the popup and wait before changing/releasing the target branch.
 * @param root A live or closing node of the UI thread, not NULL; the caller holds the tree.
 * @return OK or SDK error; the basic build does not have any hints and the call is safe.
 */
tkui_status tkui_sdl_app_tooltip_cancel_branch(tkui_widget *root)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = root->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, root);
    const tkui_widget *target = (const tkui_widget *)tkui_core_tree_find(
        &tkui_sdl_app_tree, window, window->tooltip_target);
    tkui_status status = TKUI_OK;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
    if (!target || tooltip_in_branch(target, root))
    {
        status = tooltip_cancel(window);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
#else
    (void)root;
    return TKUI_OK;
#endif
}

/**
 * @brief Handles readonly popup events and cancels hover before any user action.
 * @param app The retained UI thread application, not NULL.
 * @param event Borrowed snapshot, not NULL.
 * @return OK or release/SDK error; no component events.
 */
tkui_status tkui_sdl_app_tooltip_event(tkui_app *app, const tkui_sdl_event *event)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_widget *window;
    tkui_status status = TKUI_OK;
    tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(app);
    for (window = app->state.windows; window && status == TKUI_OK;
         window = window->state.next_window)
    {
        if (window->state.dead)
        {
            continue;
        }
        if (window->tooltip_popup && event->window == window->tooltip_popup->native)
        {
            if (event->type == TKUI_SDL_EVENT_CLOSE || !window->tooltip_popup->canvas)
            {
                status = tooltip_cancel(window);
            }
            else
            {
                status =
                    tooltip_status(tkui_sdl_canvas_handle(window->tooltip_popup->canvas, event));
            }
        }
        else if (event->type == TKUI_SDL_EVENT_QUIT ||
                 event->type == TKUI_SDL_EVENT_SETTINGS_CHANGED)
        {
            status = tooltip_cancel(window);
        }
        else if (event->window == window->native)
        {
            if (event->type == TKUI_SDL_EVENT_POINTER_MOVE && !event->buttons)
            {
                window->tooltip_ready = 1;
            }
            else if (event->type != TKUI_SDL_EVENT_POINTER_ENTER &&
                     event->type != TKUI_SDL_EVENT_EXPOSED && event->type != TKUI_SDL_EVENT_SHOWN &&
                     event->type != TKUI_SDL_EVENT_FOCUS_GAINED)
            {
                status = tooltip_cancel(window);
            }
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
#else
    (void)app;
    (void)event;
    return TKUI_OK;
#endif
}

/**
 * @brief Runs one hover deadline window and draws a tooltip without its own timer/thread.
 * @param window Live held window under SDK guard, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline The required minimum of the next wake, not NULL.
 * @return OK or release/draw error; optional new popup in OOM does not interrupt UI.
 */
tkui_status tkui_sdl_app_tooltip_frame(tkui_window *window, uint64_t now, uint64_t *deadline)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = window->state.app;
    tkui_widget *target = NULL;
    int32_t x, y;
    uint32_t delay = tkui_sdl_preferences_hover_delay();
    uint64_t due;
    if (window->tooltip_ready && !window->state.dead && window->state.visible &&
        window->input.pointer_valid && !window->input.captured && !window->input.key_owner &&
        !app->state.menu_active && !app->number_popup && !app->combo_popup &&
        tkui_core_point_to_pixels(window->input.pointer_x,
                                  window->input.pointer_y,
                                  window->size.width,
                                  window->size.height,
                                  window->size.pixel_width,
                                  window->size.pixel_height,
                                  &x,
                                  &y))
    {
        target = (tkui_widget *)tkui_core_hit_find(
            &tkui_sdl_app_tree, window, x, y, tooltip_hit_read, window);
    }
    if (!target)
    {
        return tooltip_cancel(window);
    }
    if (window->tooltip_popup)
    {
        if (!window->tooltip_popup->canvas || target->state.id != window->tooltip_target ||
            window->tooltip_popup->high_contrast != app->state.high_contrast ||
            !tkui_core_themes_equal(&window->tooltip_popup->theme, &app->state.effective_theme))
        {
            return tooltip_cancel(window);
        }
        {
            tkui_status status = tooltip_render(window->tooltip_popup);
            if (status != TKUI_OK)
            {
                tkui_status cleanup = tooltip_cancel(window);
                tkui_sdl_app_remember(app, status);
                return cleanup;
            }
            return TKUI_OK;
        }
    }
    if (window->tooltip_target != target->state.id ||
        window->tooltip_x != window->input.pointer_x ||
        window->tooltip_y != window->input.pointer_y)
    {
        window->tooltip_target = target->state.id;
        window->tooltip_x = window->input.pointer_x;
        window->tooltip_y = window->input.pointer_y;
        window->tooltip_since = now;
    }
    due = UINT64_MAX - window->tooltip_since < delay ? UINT64_MAX : window->tooltip_since + delay;
    if (now < due)
    {
        if (*deadline > due)
        {
            *deadline = due;
        }
        return TKUI_OK;
    }
    {
        tkui_status status = tooltip_show(window, target);
        if (status != TKUI_OK && !window->tooltip_popup)
        {
            /* The hint is optional: do not stop the input and do not create an infinite retry. */
            window->tooltip_ready = 0;
            tkui_sdl_app_remember(app, status);
            return TKUI_OK;
        }
        return status;
    }
#else
    (void)window;
    (void)now;
    (void)deadline;
    return TKUI_OK;
#endif
}

/**
 * @brief Checks the availability of the text hint after the thread/lifetime.
 * @param node Borrowed handle or NULL.
 * @return OK or error; basic configuration without text returns UNSUPPORTED.
 */
static tkui_status tooltip_check(const tkui_widget *node)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_remember(node->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Accepts a ready-made custom UTF-8 string after successfully canceling the previous popup.
 * @param node A valid live UI thread node, not NULL.
 * @param text A new custom string or NULL to delete; passed only on success.
 * @return OK or SDK error; if failed, the string is released, the previous text is retained.
 */
static tkui_status tooltip_assign(tkui_widget *node, char *text)
{
    tkui_app *app = node->state.app;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    status = tkui_sdl_app_tooltip_cancel_branch(node);
    if (status == TKUI_OK)
    {
        tkui_free(node->tooltip);
        node->tooltip = text;
    }
    else
    {
        tkui_free(text);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}
#endif

/**
 * @brief Copy strict UTF-8 hint without changing the element text and layout.
 * @param node A live UI thread element or NULL.
 * @param text UTF-8 up to 65536 bytes; NULL/empty string removes the hint.
 * @return OK or validation/memory/SDK error; previous string is saved on failure.
 */
tkui_status tkui_set_tooltip_utf8(tkui_widget *node, const char *text)
{
    tkui_status status = tooltip_check(node);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        size_t bytes;
        char *copy = NULL;
        text = text ? text : "";
        if (!tkui_utf8_validate(text))
        {
            return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
        }
        bytes = strlen(text);
        if (bytes > 65536)
        {
            return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_FORMAT);
        }
        if (!strcmp(node->tooltip ? node->tooltip : "", text))
        {
            return TKUI_OK;
        }
        if (bytes)
        {
            copy = (char *)tkui_alloc(bytes + 1);
            if (!copy)
            {
                return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_MEMORY);
            }
            memcpy(copy, text, bytes + 1);
        }
        return tooltip_assign(node, copy);
    }
#else
    (void)text;
    return status;
#endif
}

/**
 * @brief Reads the tooltip in UTF-8 without allocating memory.
 * @param node A live UI thread element or NULL.
 * @param buffer Output either NULL; small buffer is preserved, internal text is not overridden.
 * @param capacity Capacity in bytes, including zero.
 * @return Required bytes with zero or 0 on error; no hint requires one byte.
 */
size_t tkui_get_tooltip_utf8(const tkui_widget *node, char *buffer, size_t capacity)
{
    if (tooltip_check(node) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = node->tooltip ? node->tooltip : "";
        size_t bytes = strlen(text) + 1;
        if (buffer && capacity >= bytes)
        {
            memcpy(buffer, text, bytes);
        }
        return bytes;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Assigns a classic hint through a single UTF-8 string without duplicating ownership.
 * @param node A live UI thread element or NULL.
 * @param text Completed valid wchar_t text; NULL/empty removes the hint.
 * @return OK or Unicode/memory/SDK error; fail preserves the previous text.
 */
tkui_status tkui_set_tooltip(tkui_widget *node, const wchar_t *text)
{
    tkui_status status = tooltip_check(node);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        size_t bytes;
        char *copy;
        if (!text || !*text)
        {
            return tkui_set_tooltip_utf8(node, NULL);
        }
        bytes = tkui_wide_to_utf8(text, NULL, 0);
        if (!bytes || bytes > 65537)
        {
            return tkui_sdl_app_remember(node->state.app,
                                         bytes ? TKUI_ERROR_FORMAT : TKUI_ERROR_ARGUMENT);
        }
        copy = (char *)tkui_alloc(bytes);
        if (!copy)
        {
            return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_MEMORY);
        }
        tkui_wide_to_utf8(text, copy, bytes);
        return tooltip_assign(node, copy);
    }
#else
    (void)text;
    return status;
#endif
}

/**
 * @brief Reads classic hint through strict cross-platform conversion without allocations.
 * @param node A live UI thread element or NULL.
 * @param buffer Output wchar_t or NULL; small buffer is saved.
 * @param capacity wchar_t with a terminating NUL; if NULL, the buffer is ignored.
 * @return The required wchar_t number or 0 on error; no hint requires one element.
 */
size_t tkui_get_tooltip(const tkui_widget *node, wchar_t *buffer, size_t capacity)
{
    if (tooltip_check(node) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = node->tooltip ? node->tooltip : "";
        size_t units = tkui_utf8_to_wide(text, NULL, 0);
        if (buffer && capacity >= units)
        {
            tkui_utf8_to_wide(text, buffer, capacity);
        }
        return units;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}
