/** @file tkui_sdl_app_picker.c @brief Snapshots, locale and atomic SDL layout of date/time fields. */
#include "tkui_sdl_app_picker_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <tactik/core/tkui_datetime_model.h>
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_date.h>
#include <SDL3/SDL.h>

/**
 * @brief Reads the current local date via the built-in SDL clock API.
 * @param result Mandatory date output without time/zone; saved on error.
 * @return OK or PLATFORM/FORMAT if the clock is not available or the year is outside 0001..9999.
 */
static tkui_status calendar_today(tkui_date *result)
{
    SDL_Time ticks;
    SDL_DateTime time;
    tkui_date date;
    if (!SDL_GetCurrentTime(&ticks) || !SDL_TimeToDateTime(ticks, &time, true))
    {
        return TKUI_ERROR_PLATFORM;
    }
    date.year = time.year;
    date.month = time.month;
    date.day = time.day;
    if (!tkui_core_date_valid(date))
    {
        return TKUI_ERROR_FORMAT;
    }
    *result = date;
    return TKUI_OK;
}

/**
 * @brief Builds a frame of the general model with the locale allowed, explicit layout and current unfold.
 * @param node A live date/time field with resources, not NULL.
 * @param theme Borrowed effective theme, not NULL.
 * @param style Borrowed valid style, not NULL.
 * @param scale The window scale is checked (0.512)].
 * @param high_contrast A non-zero value selects system colors.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or clock/locale/memory/font/text error; previous frame remains unchanged.
 */
static tkui_status picker_snapshot(tkui_widget *node,
                                   const tkui_theme *theme,
                                   const tkui_style *style,
                                   float scale,
                                   int high_contrast,
                                   tkui_sdl_picker_view **result)
{
    tkui_sdl_picker_options options = { 0 };
    char text[2048] = "";
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_status status;
    *result = NULL;
    if (node->state.datetime.has_value)
    {
        size_t required = node->state.kind == TKUI_TIME_PICKER
                              ? tkui_calendar_locale_time_text(node->picker->locale,
                                                               node->state.datetime.time,
                                                               node->state.datetime.clock,
                                                               text,
                                                               sizeof(text))
                              : tkui_calendar_locale_date_text(node->picker->locale,
                                                               node->state.calendar.date,
                                                               node->state.datetime.date_fields,
                                                               text,
                                                               sizeof(text));
        if (!required || required > sizeof(text))
        {
            return TKUI_ERROR_FORMAT;
        }
    }
    /* The NULL tooltip retains the built-in English string of the previous native path. */
    options.text = node->state.datetime.has_value         ? text
                   : node->picker->placeholder            ? node->picker->placeholder
                   : node->state.kind == TKUI_TIME_PICKER ? "Select a time"
                                                          : "Select a date";
    options.theme = theme;
    options.style = style;
    options.scale = scale;
    options.high_contrast = high_contrast;
    options.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    options.alignment = (tkui_text_alignment)node->state.text_align;
    options.has_value = node->state.datetime.has_value;
    options.open = node->state.app->picker_active == node &&
                   (node->state.app->picker_popup || node->state.app->picker_list_popup);
    options.invalid = node->state.validation.invalid;
    options.path = path && *path ? path : NULL;
    options.bounds.right = 160;
    options.bounds.bottom = 32;
    if (node->state.layout_placed)
    {
        options.bounds = node->state.layout_bounds;
    }
    status = tkui_sdl_picker_view_create(&options, result);
    if (status == TKUI_OK)
    {
        tkui_sdl_picker_view_copy_motion(*result, node->picker->view);
    }
    return status;
}

void tkui_sdl_app_picker_destroy(tkui_sdl_app_picker *resource)
{
    if (resource)
    {
        tkui_sdl_picker_view_destroy(resource->view);
        tkui_sdl_picker_view_destroy(resource->pending);
        tkui_calendar_locale_destroy(resource->locale);
        tkui_free(resource->locale_name);
        tkui_free(resource->placeholder);
        tkui_free(resource);
    }
}

tkui_status tkui_sdl_app_picker_stage(tkui_widget *node,
                                      const tkui_theme *theme,
                                      float scale,
                                      int high_contrast)
{
    tkui_sdl_picker_view *candidate = NULL;
    tkui_status status;
    if (!node->picker)
    {
        tkui_date today;
        node->picker = (tkui_sdl_app_picker *)tkui_alloc(sizeof(*node->picker));
        if (!node->picker)
        {
            return TKUI_ERROR_MEMORY;
        }
        status = tkui_calendar_locale_create(NULL, &node->picker->locale);
        if (status == TKUI_OK)
        {
            status = calendar_today(&today);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
        node->state.calendar.date = today;
        node->state.calendar.year = today.year;
        node->state.calendar.month = today.month;
        node->state.calendar.picker_index = today.month - 1;
        /* DatePicker retains the previous dynamic range; the value remains empty. */
        if (node->state.kind == TKUI_DATE_PICKER)
        {
            node->state.calendar.minimum.year = today.year > 100 ? today.year - 100 : 1;
            node->state.calendar.maximum.year = today.year < 9899 ? today.year + 100 : 9999;
        }
    }
    status = picker_snapshot(node, theme, &node->state.style, scale, high_contrast, &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_app_picker *resource = node->picker;
        tkui_sdl_picker_view_destroy(resource->pending);
        resource->pending = candidate;
        resource->theme = *theme;
        resource->style = node->state.style;
        resource->scale = scale;
        resource->high_contrast = high_contrast;
        resource->staged = 1;
    }
    return status;
}

tkui_status tkui_sdl_app_picker_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_picker *resource = node->picker;
    tkui_sdl_picker_view *candidate = NULL;
    tkui_sdl_picker_view **target = resource->staged ? &resource->pending : &resource->view;
    tkui_status status;
    /* The modified model, font and layout are already published through the stage. Repeated layout of
     * the same area saves the frame and does not create new OOM points. */
    if (tkui_sdl_picker_view_matches_bounds(*target, &node->state.layout_bounds))
    {
        return TKUI_OK;
    }
    status = picker_snapshot(
        node,
        resource->staged ? &resource->theme : &node->state.app->state.effective_theme,
        resource->staged ? &resource->style : &node->state.style,
        resource->staged ? resource->scale : window->size.display_scale,
        resource->staged ? resource->high_contrast : node->state.app->state.high_contrast,
        &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_picker_view_destroy(*target);
        *target = candidate;
    }
    return status;
}

void tkui_sdl_app_picker_finish(tkui_widget *node, int commit)
{
    tkui_sdl_app_picker *resource = node->picker;
    if (resource)
    {
        if (commit && resource->pending)
        {
            tkui_sdl_picker_view_destroy(resource->view);
            resource->view = resource->pending;
        }
        else
        {
            tkui_sdl_picker_view_destroy(resource->pending);
        }
        resource->pending = NULL;
        resource->staged = 0;
    }
}

tkui_status tkui_sdl_app_picker_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    int natural_width, height;
    const tkui_sdl_app_picker *resource = node->picker;
    tkui_status status = tkui_sdl_picker_view_metrics(
        resource->staged ? resource->pending : resource->view, &natural_width, &height);
    (void)width;
    (void)context;
    if (status == TKUI_OK)
    {
        int value = vertical ? height : natural_width;
        *extent = value > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : value;
    }
    return status;
}

tkui_status tkui_sdl_app_picker_publish(tkui_widget *node)
{
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_status status;
    if (!window->state.update_depth)
    {
        return tkui_sdl_app_text_relayout_atomic(window);
    }
    status = tkui_sdl_app_picker_stage(
        node, &app->state.effective_theme, window->size.display_scale, app->state.high_contrast);
    tkui_sdl_app_picker_finish(node, status == TKUI_OK);
    if (status == TKUI_OK)
    {
        window->state.layout_pending = 1;
    }
    return status;
}

int tkui_sdl_app_picker_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset)
{
    tkui_sdl_app_picker *resource = node->picker;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int available = !node->state.dead && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                    tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    int active;
    tkui_sdl_picker_view_enabled(resource->view, available);
    tkui_sdl_picker_view_open(
        resource->view,
        available && node->state.app->picker_active == node &&
            (node->state.app->picker_popup || node->state.app->picker_list_popup));
    active =
        tkui_sdl_picker_view_motion(resource->view,
                                    !reset && available && node->state.hover,
                                    !reset && available && node->state.pressed,
                                    !reset && available && node->state.app->state.animate_controls,
                                    (uint32_t)now);
    if (active || resource->motion_active || reset)
    {
        /* The last frame is also needed: after it, the runner no longer sets the wake-up. */
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    resource->motion_active = active;
    if (active && deadline)
    {
        uint64_t next = now > UINT64_MAX - 15 ? UINT64_MAX : now + 15;
        if (next < *deadline)
        {
            *deadline = next;
        }
    }
    return active;
}

tkui_status tkui_sdl_app_picker_set_appearance(tkui_widget *node,
                                               const tkui_style *style,
                                               tkui_text_align alignment)
{
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_style previous_style = node->state.style;
    tkui_text_align previous_alignment = node->state.text_align;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    if (style)
    {
        node->state.style = *style;
    }
    else
    {
        node->state.text_align = alignment;
    }
    status = tkui_sdl_app_picker_publish(node);
    if (status != TKUI_OK)
    {
        node->state.style = previous_style;
        node->state.text_align = previous_alignment;
    }
    else
    {
        status = tkui_sdl_app_picker_popup_cancel_branch(node);
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_refresh_input(window);
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}
#endif
