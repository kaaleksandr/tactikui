/** @file tkui_sdl_app_breadcrumb.c @brief Public model and images of SDL BreadcrumbBar. */
#include "tkui_sdl_app_breadcrumb_internal.h"
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_utf8_types.h>
#include <tactik/tkui_unicode.h>
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_layout.h>
#include <SDL3/SDL.h>

/**
 * @brief Builds a snapshot of the current model with explicitly specified layout.
 * @param node A live path string with a model, not NULL.
 * @param theme Borrowed theme, not NULL.
 * @param style Borrowed style, not NULL.
 * @param scale The window scale is checked.
 * @param high_contrast A non-zero value selects system colors.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or error; the existing frame is not changed.
 */
static tkui_status breadcrumb_snapshot(tkui_widget *node,
                                       const tkui_theme *theme,
                                       const tkui_style *style,
                                       float scale,
                                       int high_contrast,
                                       tkui_sdl_breadcrumb_view **result)
{
    tkui_sdl_breadcrumb_options options = { 0 };
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_status status;
    options.theme = theme;
    options.style = style;
    options.scale = scale;
    options.high_contrast = high_contrast;
    options.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    options.alignment = (tkui_text_alignment)node->state.text_align;
    options.path = path && *path ? path : NULL;
    options.bounds.right = 160;
    options.bounds.bottom = 32;
    if (node->state.layout_placed)
    {
        options.bounds = node->state.layout_bounds;
    }
    status = tkui_sdl_breadcrumb_view_create(&node->breadcrumb->model, &options, result);
    if (status == TKUI_OK)
    {
        tkui_sdl_breadcrumb_view_copy_motion(*result, node->breadcrumb->view);
    }
    return status;
}

void tkui_sdl_app_breadcrumb_destroy(tkui_sdl_app_breadcrumb *resource)
{
    if (resource)
    {
        tkui_sdl_breadcrumb_view_destroy(resource->view);
        tkui_sdl_breadcrumb_view_destroy(resource->pending);
        tkui_core_combo_model_dispose(&resource->model);
        tkui_free(resource);
    }
}

tkui_status tkui_sdl_app_breadcrumb_stage(tkui_widget *node,
                                          const tkui_theme *theme,
                                          float scale,
                                          int high_contrast)
{
    tkui_sdl_breadcrumb_view *candidate = NULL;
    tkui_status status;
    if (!node->breadcrumb)
    {
        node->breadcrumb = (tkui_sdl_app_breadcrumb *)tkui_alloc(sizeof(*node->breadcrumb));
        if (!node->breadcrumb)
        {
            return TKUI_ERROR_MEMORY;
        }
        tkui_core_combo_model_init(&node->breadcrumb->model);
        node->breadcrumb->current = TKUI_CORE_BREADCRUMB_NONE;
        node->breadcrumb->hover = TKUI_CORE_BREADCRUMB_NONE;
        node->breadcrumb->pressed = TKUI_CORE_BREADCRUMB_NONE;
    }
    status = breadcrumb_snapshot(node, theme, &node->state.style, scale, high_contrast, &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_app_breadcrumb *resource = node->breadcrumb;
        tkui_sdl_breadcrumb_view_destroy(resource->pending);
        resource->pending = candidate;
        resource->theme = *theme;
        resource->style = node->state.style;
        resource->scale = scale;
        resource->high_contrast = high_contrast;
        resource->staged = 1;
    }
    return status;
}

tkui_status tkui_sdl_app_breadcrumb_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_breadcrumb *resource = node->breadcrumb;
    tkui_sdl_breadcrumb_view *candidate = NULL;
    tkui_status status = breadcrumb_snapshot(
        node,
        resource->staged ? &resource->theme : &node->state.app->state.effective_theme,
        resource->staged ? &resource->style : &node->state.style,
        resource->staged ? resource->scale : window->size.display_scale,
        resource->staged ? resource->high_contrast : node->state.app->state.high_contrast,
        &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_breadcrumb_view **target = resource->staged ? &resource->pending : &resource->view;
        tkui_sdl_breadcrumb_view_destroy(*target);
        *target = candidate;
    }
    return status;
}

void tkui_sdl_app_breadcrumb_finish(tkui_widget *node, int commit)
{
    tkui_sdl_app_breadcrumb *resource = node->breadcrumb;
    if (resource)
    {
        if (commit && resource->pending)
        {
            tkui_sdl_breadcrumb_view_destroy(resource->view);
            resource->view = resource->pending;
        }
        else
        {
            tkui_sdl_breadcrumb_view_destroy(resource->pending);
        }
        resource->pending = NULL;
        resource->staged = 0;
    }
}

tkui_status tkui_sdl_app_breadcrumb_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_breadcrumb_layout layout;
    int natural_width, height;
    const tkui_sdl_app_breadcrumb *resource = node->breadcrumb;
    tkui_status status = tkui_sdl_breadcrumb_view_metrics(
        resource->staged ? resource->pending : resource->view, &layout, &natural_width, &height);
    (void)width;
    (void)context;
    if (status == TKUI_OK)
    {
        int value = vertical ? height : natural_width;
        *extent = value > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT : value;
    }
    return status;
}
#endif

/**
 * @brief Checks the stream, lifetime, type and availability of the text backend.
 * @param widget Borrowed handle or NULL.
 * @return OK or error; without text returns UNSUPPORTED before accessing resources.
 */
static tkui_status breadcrumb_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind != TKUI_BREADCRUMB_BAR)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Atomically replaces the path with strict UTF-8 copies without a selection event.
 * @param widget A live UI thread path string or NULL.
 * @param items Borrowing items with non-zero UTF-8 text; NULL is allowed at count=0.
 * @param count A non-negative number of points; data is not copied or released.
 * @return OK or error; fail saves the model, current item, and committed frame.
 */
tkui_status tkui_breadcrumb_bar_set_items_utf8(tkui_widget *widget,
                                               const tkui_breadcrumb_item_utf8 *items,
                                               int count)
{
    tkui_status status = breadcrumb_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (count < 0 || (count && !items))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_combo_model candidate, previous;
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_sdk_guard guard;
        int index;
        for (index = 0; index < count; ++index)
        {
            if (!items[index].text || !tkui_utf8_validate(items[index].text))
            {
                return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            }
        }
        tkui_core_combo_model_init(&candidate);
        for (index = 0; index < count; ++index)
        {
            status = tkui_core_combo_model_insert(
                &candidate, index, items[index].text, items[index].data);
            if (status != TKUI_OK)
            {
                tkui_core_combo_model_dispose(&candidate);
                return tkui_sdl_app_remember(app, status);
            }
        }
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        previous = widget->breadcrumb->model;
        candidate.revision = previous.revision + 1;
        if (!candidate.revision)
        {
            candidate.revision = 1;
        }
        widget->breadcrumb->model = candidate;
        if (window->state.update_depth)
        {
            status = tkui_sdl_app_breadcrumb_stage(widget,
                                                   &app->state.effective_theme,
                                                   window->size.display_scale,
                                                   app->state.high_contrast);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_menu_cancel_branch(widget);
            }
            tkui_sdl_app_breadcrumb_finish(widget, status == TKUI_OK);
            if (status == TKUI_OK)
            {
                window->state.layout_pending = 1;
            }
        }
        else
        {
            status = tkui_sdl_app_text_relayout_atomic(window);
        }
        if (status != TKUI_OK)
        {
            widget->breadcrumb->model = previous;
            tkui_core_combo_model_dispose(&candidate);
        }
        else
        {
            widget->breadcrumb->current = count ? count - 1 : TKUI_CORE_BREADCRUMB_NONE;
            ++widget->breadcrumb->input_serial;
            tkui_sdl_app_breadcrumb_cancel(widget);
            widget->breadcrumb->menu_revision = 0;
            tkui_sdl_app_breadcrumb_motion(widget, tkui_sdl_ticks(), NULL, 1);
            tkui_core_combo_model_dispose(&previous);
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return status;
#endif
}

/**
 * @brief Copy classic items through a single UTF-8 path.
 * @param widget A live UI thread path string or NULL.
 * @param items Borrowing items with strict wchar_t text; NULL allowed at count=0.
 * @param count Non-negative number of points; data pointers are borrowed.
 * @return OK or conversion/memory/resource error; previous path is retained on failure.
 */
tkui_status tkui_breadcrumb_bar_set_items(tkui_widget *widget,
                                          const tkui_breadcrumb_item *items,
                                          int count)
{
    tkui_breadcrumb_item_utf8 *copy = NULL;
    tkui_status status = breadcrumb_check(widget);
    int index;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (count < 0 || (count && !items))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if ((size_t)count > SIZE_MAX / sizeof(*copy))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
    }
    for (index = 0; index < count; ++index)
    {
        if (!tkui_wide_to_utf8(items[index].text, NULL, 0))
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
    }
    if (count)
    {
        copy = (tkui_breadcrumb_item_utf8 *)tkui_alloc((size_t)count * sizeof(*copy));
        if (!copy)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
        }
    }
    for (index = 0; index < count; ++index)
    {
        size_t bytes = tkui_wide_to_utf8(items[index].text, NULL, 0);
        char *text = (char *)tkui_alloc(bytes);
        if (!text)
        {
            status = TKUI_ERROR_MEMORY;
            break;
        }
        tkui_wide_to_utf8(items[index].text, text, bytes);
        copy[index].text = text;
        copy[index].data = items[index].data;
    }
    if (status == TKUI_OK)
    {
        status = tkui_breadcrumb_bar_set_items_utf8(widget, copy, count);
    }
    for (index = 0; index < count; ++index)
    {
        tkui_free((void *)copy[index].text);
    }
    tkui_free(copy);
    return tkui_sdl_app_remember(widget->state.app, status);
}

/**
 * @brief Returns the number of items, including hidden ancestors.
 * @param widget The borrowed UI thread path string or NULL.
 * @return Number of items or 0 if path is empty/check error.
 */
int tkui_breadcrumb_bar_get_count(const tkui_widget *widget)
{
    if (breadcrumb_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return widget->breadcrumb->model.count;
#else
    return 0;
#endif
}

/**
 * @brief Checks the existence of the source index of the item before reading resources.
 * @param widget Borrowed handle or NULL.
 * @param index The base index from zero, including hidden ancestors.
 * @return OK or check/index error.
 */
static tkui_status breadcrumb_index(const tkui_widget *widget, int index)
{
    tkui_status status = breadcrumb_check(widget);
    if (status == TKUI_OK && (index < 0 || index >= tkui_breadcrumb_bar_get_count(widget)))
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Copy the UTF-8 caption entirely or report the required capacity.
 * @param widget The borrowed UI thread path string or NULL.
 * @param index The base index is zero.
 * @param buffer Caller code output without internal string alias; NULL requests size.
 * @param capacity Capacity in bytes with zero; insufficient saves buffer.
 * @return Required bytes with zero or 0 if check/index fails.
 */
size_t tkui_breadcrumb_bar_get_item_text_utf8(const tkui_widget *widget,
                                              int index,
                                              char *buffer,
                                              size_t capacity)
{
    if (breadcrumb_index(widget, index) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = widget->breadcrumb->model.items[index].text;
        size_t required = strlen(text) + 1;
        if (buffer && capacity >= required)
        {
            memcpy(buffer, text, required);
        }
        return required;
    }
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Copy the caption to the platform wchar_t without partial writing.
 * @param widget The borrowed UI thread path string or NULL.
 * @param index The base index is zero.
 * @param buffer Caller code output or NULL for size request.
 * @param capacity Capacity in wchar_t with zero; insufficient saves buffer.
 * @return Required capacity with zero or 0 if check/index error.
 */
size_t tkui_breadcrumb_bar_get_item_text(const tkui_widget *widget,
                                         int index,
                                         wchar_t *buffer,
                                         size_t capacity)
{
    if (breadcrumb_index(widget, index) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(widget->breadcrumb->model.items[index].text, buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

/**
 * @brief Returns the borrowed user data of the item.
 * @param widget The borrowed UI thread path string or NULL.
 * @param index The base index is zero.
 * @return data without ownership transfer or NULL in case of empty data/error.
 */
void *tkui_breadcrumb_bar_get_item_data(const tkui_widget *widget, int index)
{
    if (breadcrumb_index(widget, index) != TKUI_OK)
    {
        return NULL;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return widget->breadcrumb->model.items[index].data;
#else
    return NULL;
#endif
}
