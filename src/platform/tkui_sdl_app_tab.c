/** @file tkui_sdl_app_tab.c @brief Ownership of snapshots of public SDL TabView. */
#include "tkui_sdl_app_tab_internal.h"
#include "tkui_sdl_app_data_drag_internal.h"
#include <tactik/core/tkui_layout.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_events.h>
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_scroll_motion.h>
#include <tactik/core/tkui_number_model.h>
#include <SDL3/SDL.h>

/**
 * @brief Requests the redrawing of the headings and service buttons in the common tab bar.
 * @param node A live TabView with resources, not NULL; the snapshot may still be waiting to be published.
 * @param window Borrowed window of component, not NULL.
 * @return Returns nothing; the finished strip is included in the area of the next frame.
 */
static void tab_invalidate_strip(const tkui_widget *node, tkui_window *window)
{
    tkui_tab_layout layout;
    int scroll;
    if (tkui_sdl_tab_view_metrics(node->tab->view, &layout, &scroll) == TKUI_OK)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &layout.strip);
    }
}

/**
 * @brief Prepares and publishes headers within the current TabView boundaries under the SDK hold.
 * @param view Live TabView UI thread, not NULL.
 * @param window The view window of the UI thread, not NULL; can be located inside the update package.
 * @return OK or preparation error with commit frame saved; caller recalls properties.
 */
static tkui_status tab_publish_strip(tkui_widget *view, tkui_window *window)
{
    tkui_app *app = view->state.app;
    tkui_status status;
    status = tkui_sdl_app_tab_stage(
        view, &app->state.effective_theme, window->size.display_scale, app->state.high_contrast);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_menu_cancel_branch(window->state.update_depth ? view : window);
    }
    tkui_sdl_app_tab_finish(view, status == TKUI_OK);
    if (status == TKUI_OK && window->state.update_depth)
    {
        window->state.layout_pending = 1;
    }
    return status;
}

/**
 * @brief Publish tab changes that can change the page layout.
 * @param view Live TabView UI thread under SDK guard, not NULL.
 * @param window Borrowed tab window, not NULL.
 * @return OK or preparation error; inside the package, the layout is completed by end_update.
 */
static tkui_status tab_publish(tkui_widget *view, tkui_window *window)
{
    return window->state.update_depth ? tab_publish_strip(view, window)
                                      : tkui_sdl_app_text_relayout_atomic(window);
}

tkui_status tkui_sdl_app_tab_set_appearance(tkui_widget *node,
                                            const tkui_style *style,
                                            tkui_text_align alignment)
{
    tkui_app *app = node->state.app;
    tkui_widget *view = node->tab ? node : node->state.parent;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, view);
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
    status = tab_publish(view, window);
    if (status != TKUI_OK)
    {
        node->state.style = previous_style;
        node->state.text_align = previous_alignment;
    }
    else
    {
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        status = tkui_sdl_app_refresh_input(window);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

tkui_status tkui_sdl_app_tab_set_header(tkui_widget *page, const char *text)
{
    tkui_app *app = page->state.app;
    tkui_widget *view = page->state.parent;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, view);
    char *previous = page->text;
    size_t bytes = strlen(text) + 1;
    char *copy;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    if (!strcmp(previous, text))
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    copy = (char *)tkui_alloc(bytes);
    if (!copy)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
    }
    memcpy(copy, text, bytes);
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    page->text = copy;
    status = tab_publish(view, window);
    if (status != TKUI_OK)
    {
        page->text = previous;
        tkui_free(copy);
    }
    else
    {
        tkui_free(previous);
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        status = tkui_sdl_app_refresh_input(window);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Copies the child page headers to an independent CPU snapshot.
 * @param node Live TabView with model, not NULL; tree stable under SDK guard.
 * @param theme Borrowed theme, not NULL.
 * @param style Borrowed container style, not NULL.
 * @param scale Verified DPI scale.
 * @param high_contrast A non-zero value includes system colors.
 * @param result Mandatory possessive output, NULL on failure.
 * @return OK or error; current resources and logical scroll remain unchanged.
 */
static tkui_status tab_snapshot(tkui_widget *node,
                                const tkui_theme *theme,
                                const tkui_style *style,
                                float scale,
                                int high_contrast,
                                tkui_sdl_tab_view **result)
{
    tkui_sdl_tab_options options = { 0 };
    tkui_sdl_tab_entry *entries = NULL;
    tkui_widget *page;
    tkui_status status;
    int index = 0;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    *result = NULL;
    if ((size_t)node->state.tab_view.count > SIZE_MAX / sizeof(*entries))
    {
        return TKUI_ERROR_MEMORY;
    }
    if (node->state.tab_view.count)
    {
        entries = (tkui_sdl_tab_entry *)tkui_alloc(node->state.tab_view.count * sizeof(*entries));
        if (!entries)
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    for (page = node->state.first_child; page; page = page->state.next)
    {
        if (index >= node->state.tab_view.count || page->state.kind != TKUI_TAB_VIEW_ITEM)
        {
            tkui_free(entries);
            return TKUI_ERROR_ARGUMENT;
        }
        entries[index].id = page->state.id;
        entries[index].text = page->text ? page->text : "";
        entries[index].icon = page->tab_icon;
        entries[index].style = &page->state.style;
        entries[index].alignment = (tkui_text_alignment)page->state.text_align;
        entries[index].visible = page->state.visible;
        entries[index].enabled = page->state.enabled;
        entries[index].closable = page->state.tab_view.closable;
        ++index;
    }
    if (index != node->state.tab_view.count)
    {
        tkui_free(entries);
        return TKUI_ERROR_ARGUMENT;
    }
    options.theme = theme;
    options.style = style;
    options.state = &node->state.tab_view;
    options.scale = scale;
    options.high_contrast = high_contrast;
    options.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    options.path = path && *path ? path : NULL;
    options.padding = node->state.layout.padding;
    options.reveal_current = node->tab->reveal == 1;
    options.reveal_focus = node->tab->reveal == 2;
    options.bounds.right = 320;
    options.bounds.bottom = 200;
    if (node->state.layout_placed)
    {
        options.bounds = node->state.layout_bounds;
    }
    status = tkui_sdl_tab_view_create(entries, &options, result);
    tkui_free(entries);
    if (status == TKUI_OK)
    {
        tkui_sdl_tab_view_copy_motion(*result, node->tab->view);
    }
    return status;
}

void tkui_sdl_app_tab_destroy(tkui_sdl_app_tab *resource)
{
    if (resource)
    {
        tkui_sdl_tab_view_destroy(resource->view);
        tkui_sdl_tab_view_destroy(resource->pending);
        tkui_free(resource);
    }
}

tkui_status tkui_sdl_app_tab_stage(tkui_widget *node,
                                   const tkui_theme *theme,
                                   float scale,
                                   int high_contrast)
{
    tkui_sdl_tab_view *candidate = NULL;
    tkui_status status;
    if (!node->tab)
    {
        node->tab = (tkui_sdl_app_tab *)tkui_alloc(sizeof(*node->tab));
        if (!node->tab)
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    status = tab_snapshot(node, theme, &node->state.style, scale, high_contrast, &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_tab_view_destroy(node->tab->pending);
        node->tab->pending = candidate;
        node->tab->theme = *theme;
        node->tab->style = node->state.style;
        node->tab->scale = scale;
        node->tab->high_contrast = high_contrast;
        node->tab->staged = 1;
    }
    return status;
}

tkui_status tkui_sdl_app_tab_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_tab *resource = node->tab;
    tkui_sdl_tab_view *candidate = NULL;
    tkui_status status = tab_snapshot(
        node,
        resource->staged ? &resource->theme : &node->state.app->state.effective_theme,
        resource->staged ? &resource->style : &node->state.style,
        resource->staged ? resource->scale : window->size.display_scale,
        resource->staged ? resource->high_contrast : node->state.app->state.high_contrast,
        &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_tab_view **target = resource->staged ? &resource->pending : &resource->view;
        tkui_sdl_tab_view_destroy(*target);
        *target = candidate;
    }
    return status;
}

void tkui_sdl_app_tab_finish(tkui_widget *node, int commit)
{
    tkui_sdl_app_tab *resource = node->tab;
    if (resource)
    {
        if (commit && resource->pending)
        {
            tkui_tab_layout layout;
            int scroll;
            tkui_sdl_tab_view_destroy(resource->view);
            resource->view = resource->pending;
            if (tkui_sdl_tab_view_metrics(resource->view, &layout, &scroll) == TKUI_OK)
            {
                node->state.tab_view.scroll = scroll;
            }
        }
        else
        {
            tkui_sdl_tab_view_destroy(resource->pending);
        }
        resource->pending = NULL;
        resource->staged = resource->reveal = resource->layout_staged = 0;
    }
}

tkui_status tkui_sdl_app_tab_content(const tkui_widget *node,
                                     const tkui_core_rect *bounds,
                                     tkui_core_rect *result)
{
    return tkui_sdl_tab_view_content_bounds(
        node->tab->staged ? node->tab->pending : node->tab->view, bounds, result);
}

tkui_status tkui_sdl_app_tab_extent(const tkui_widget *node, int vertical, int natural, int *result)
{
    const tkui_core_rect bounds = { 0, 0, 32767, 32767 };
    tkui_core_rect content;
    tkui_status status = tkui_sdl_app_tab_content(node, &bounds, &content);
    if (status == TKUI_OK)
    {
        int extent = vertical ? content.bottom - content.top : content.right - content.left;
        *result = tkui_layout_extent_add(natural, 32767 - extent);
    }
    return status;
}
#endif

int tkui_sdl_app_tab_page_active(const tkui_widget *node)
{
    const tkui_widget *page;
    int index = 0;
    if (node->state.kind != TKUI_TAB_VIEW_ITEM || !node->state.parent ||
        node->state.parent->state.kind != TKUI_TAB_VIEW)
    {
        return 1;
    }
    for (page = node->state.parent->state.first_child; page; page = page->state.next)
    {
        if (page == node)
        {
            return index == node->state.parent->state.tab_view.current;
        }
        ++index;
    }
    return 0;
}

/**
 * @brief Checks the appearance and lifetime of a public TabView before calling its model.
 * @param view Borrowed handle of UI thread or NULL.
 * @return OK or check/view/backend error; no memory allocated.
 */
static tkui_status tab_check(const tkui_widget *view)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)view);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (view->state.kind != TKUI_TAB_VIEW)
    {
        return tkui_sdl_app_remember(view->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_remember(view->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(view->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Checks the page and its owner before reading the header settings.
 * @param item Borrowed UI thread page or NULL; ownership is retained.
 * @return OK or error in handle, view or backend.
 */
static tkui_status tab_item_check(const tkui_widget *item)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)item);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (item->state.kind != TKUI_TAB_VIEW_ITEM || !item->state.parent)
    {
        return tkui_sdl_app_remember(item->state.app, TKUI_ERROR_ARGUMENT);
    }
    return tab_check(item->state.parent);
}

/**
 * @brief Transactionally replaces the page's own UTF-8 icon and unfolds current.
 * @param item Borrowed TabViewItem UI thread, not NULL.
 * @param icon_text Strict UTF-8 up to 65536 bytes with zero, not NULL; copied, empty removes the icon.
 * @return OK or argument/limit/prepare error; previous line and frame saved on failure.
 */
tkui_status tkui_tab_view_item_set_icon_text_utf8(tkui_widget *item, const char *icon_text)
{
    tkui_status status = tab_item_check(item);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_utf8_validate(icon_text))
    {
        return tkui_sdl_app_remember(item->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (strlen(icon_text) > 65536)
    {
        return tkui_sdl_app_remember(item->state.app, TKUI_ERROR_FORMAT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_widget *view = item->state.parent;
        tkui_app *app = item->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, view);
        char *previous = item->tab_icon;
        char *copy;
        size_t bytes = strlen(icon_text) + 1;
        tkui_sdl_app_sdk_guard guard;
        if (!strcmp(previous ? previous : "", icon_text))
        {
            return TKUI_OK;
        }
        copy = (char *)tkui_alloc(bytes);
        if (!copy)
        {
            return tkui_sdl_app_remember(app, TKUI_ERROR_MEMORY);
        }
        memcpy(copy, icon_text, bytes);
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        item->tab_icon = copy;
        view->tab->reveal = 1;
        status = tab_publish(view, window);
        if (status != TKUI_OK)
        {
            item->tab_icon = previous;
            view->tab->reveal = 0;
            tkui_free(copy);
        }
        else
        {
            tkui_free(previous);
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
            status = tkui_sdl_app_refresh_input(window);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Copy the full UTF-8 icon without changing the short buffer.
 * @param item Borrowed TabViewItem UI thread, not NULL.
 * @param buffer Borrowing output or NULL for size request.
 * @param capacity Capacity in bytes with zero; if NULL the buffer is ignored.
 * @return Required bytes with zero or 0 on error; no memory is allocated.
 */
size_t tkui_tab_view_item_get_icon_text_utf8(const tkui_widget *item, char *buffer, size_t capacity)
{
    if (tab_item_check(item) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = item->tab_icon ? item->tab_icon : "";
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
 * @brief Reads the single UTF-8 icon through strict conversion to the platform wchar_t.
 * @param item Borrowed TabViewItem UI thread, not NULL.
 * @param buffer Output UTF-16 Windows or Linux scalars; NULL requests size.
 * @param capacity Capacity in wchar_t with zero; small buffer is preserved.
 * @return Required wchar_t with zero or 0 on error; no memory is allocated.
 */
size_t tkui_tab_view_item_get_icon_text(const tkui_widget *item, wchar_t *buffer, size_t capacity)
{
    if (tab_item_check(item) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_utf8_to_wide(item->tab_icon ? item->tab_icon : "", buffer, capacity);
#else
    (void)buffer;
    (void)capacity;
    return 0;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Atomically publishes a new integer property of a strip or page.
 * @param node The checked TabView or TabViewItem of the UI thread is not NULL.
 * @param property Borrowed node state field, not NULL; lives until the end of the operation.
 * @param value The new valid value of the field.
 * @return OK or error of preparation; on failure the field and committed frame are saved.
 */
static tkui_status tab_set_property(tkui_widget *node, int *property, int value)
{
    tkui_widget *view = node->state.kind == TKUI_TAB_VIEW ? node : node->state.parent;
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, view);
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    int previous = *property;
    if (previous == value)
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    *property = value;
    view->tab->reveal = 1;
    status = tab_publish(view, window);
    if (status != TKUI_OK)
    {
        *property = previous;
        view->tab->reveal = 0;
    }
    else
    {
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
        status = tkui_sdl_app_refresh_input(window);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}
#endif

/**
 * @brief Transactionally sets the width mode of the headers with the selected tab expanded.
 * @param view Borrowed TabView UI thread, not NULL.
 * @param mode EQUAL, SIZE_TO_CONTENT or COMPACT.
 * @return OK or argument/backend/prepare error without frame change on failure.
 */
tkui_status tkui_tab_view_set_tab_width_mode(tkui_widget *view, tkui_tab_width_mode mode)
{
    tkui_status status = tab_check(view);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (mode < TKUI_TAB_WIDTH_EQUAL || mode > TKUI_TAB_WIDTH_COMPACT)
    {
        return tkui_sdl_app_remember(view->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    /* Enum is stored separately: the enum address cannot be passed as int* in portable C99. */
    {
        tkui_tab_width_mode previous = view->state.tab_view.width_mode;
        tkui_app *app = view->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, view);
        tkui_sdl_app_sdk_guard guard;
        if (mode == previous)
        {
            return TKUI_OK;
        }
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        view->state.tab_view.width_mode = mode;
        view->tab->reveal = 1;
        status = tab_publish(view, window);
        if (status != TKUI_OK)
        {
            view->state.tab_view.width_mode = previous;
            view->tab->reveal = 0;
        }
        else
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
            status = tkui_sdl_app_refresh_input(window);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Reads header width mode without preparing resources.
 * @param view Borrowed TabView UI thread or NULL.
 * @return Current mode or EQUAL if the error is caused by last_status.
 */
tkui_tab_width_mode tkui_tab_view_get_tab_width_mode(const tkui_widget *view)
{
    return tab_check(view) == TKUI_OK ? view->state.tab_view.width_mode : TKUI_TAB_WIDTH_EQUAL;
}

/**
 * @brief Transactionally changes the visibility of the add button.
 * @param view Borrowed TabView UI thread, not NULL.
 * @param visible Zero hides the button, any non-zero value shows.
 * @return OK or error; if preparation fails, field and frame are saved.
 */
tkui_status tkui_tab_view_set_add_button_visible(tkui_widget *view, int visible)
{
    tkui_status status = tab_check(view);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tab_set_property(view, &view->state.tab_view.add_visible, !!visible);
#else
    (void)visible;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Reads the visibility of the add button without changing the layout.
 * @param view Borrowed TabView UI thread or NULL.
 * @return 1 if button is visible, otherwise 0; error is written to last_status.
 */
int tkui_tab_view_get_add_button_visible(const tkui_widget *view)
{
    return tab_check(view) == TKUI_OK ? view->state.tab_view.add_visible : 0;
}

/**
 * @brief Preserves the permission of user tab rearrangement.
 * @param view Borrowed TabView UI thread, not NULL.
 * @param enabled Zero prohibits repositioning, any non-zero value allows.
 * @return OK or check failed; no memory allocated, no events sent.
 */
tkui_status tkui_tab_view_set_can_reorder(tkui_widget *view, int enabled)
{
    tkui_status status = tab_check(view);
    if (status == TKUI_OK)
    {
        view->state.tab_view.can_reorder = !!enabled;
    }
    return status;
}

/**
 * @brief Reads the permission for user tab rearrangement.
 * @param view Borrowed TabView UI thread or NULL.
 * @return 1 if resolved, otherwise 0; error is written to last_status.
 */
int tkui_tab_view_get_can_reorder(const tkui_widget *view)
{
    return tab_check(view) == TKUI_OK ? view->state.tab_view.can_reorder : 0;
}

/**
 * @brief Transactionally changes the visibility of the close page button.
 * @param item Borrowed TabViewItem UI thread, not NULL.
 * @param closable Zero prohibits closure, any non-zero value allows.
 * @return OK or error; if preparation fails, field and frame are saved.
 */
tkui_status tkui_tab_view_item_set_closable(tkui_widget *item, int closable)
{
    tkui_status status = tab_item_check(item);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tab_set_property(item, &item->state.tab_view.closable, !!closable);
#else
    (void)closable;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Reads the permission to close the page without changing the snapshot.
 * @param item Borrowing TabViewItem UI thread or NULL.
 * @return 1 if resolved, otherwise 0; error is written to last_status.
 */
int tkui_tab_view_item_get_closable(const tkui_widget *item)
{
    return tab_item_check(item) == TKUI_OK ? item->state.tab_view.closable : 0;
}

/**
 * @brief Reads the number of pages without considering their local visibility.
 * @param view Live TabView UI thread or NULL.
 * @return A non-negative number or 0 if the error is caused by last_status.
 */
int tkui_tab_view_get_count(const tkui_widget *view)
{
    return tab_check(view) == TKUI_OK ? view->state.tab_view.count : 0;
}

/**
 * @brief Borrows a page from the source index, including hidden and disabled pages.
 * @param view Live TabView UI thread or NULL; ownership is retained.
 * @param index Index from zero to count-1.
 * @return The borrowed page is either NULL with the reason in last_status.
 */
tkui_widget *tkui_tab_view_get_item(const tkui_widget *view, int index)
{
    tkui_widget *page;
    if (tab_check(view) != TKUI_OK)
    {
        return NULL;
    }
    if (index < 0 || index >= view->state.tab_view.count)
    {
        tkui_sdl_app_remember(view->state.app, TKUI_ERROR_ARGUMENT);
        return NULL;
    }
    page = view->state.first_child;
    while (index > 0 && page)
    {
        page = page->state.next;
        --index;
    }
    return page;
}

/**
 * @brief Reads the selected document without changing the focus or scrolling.
 * @param view Live TabView UI thread or NULL.
 * @return The base index is either -1 for no choice/error.
 */
int tkui_tab_view_get_current_index(const tkui_widget *view)
{
    return tab_check(view) == TKUI_OK ? view->state.tab_view.current : -1;
}

/**
 * @brief Cancels the move of the hidden page, selects a new one and sends CHANGE.
 * @param view Live TabView UI thread, not NULL.
 * @param index Index 0..count-1 or -1 to deselect; hidden/disabled allowed.
 * @return OK or error without change of selection/frame when failure to prepare resources.
 */
tkui_status tkui_tab_view_set_current_index(tkui_widget *view, int index)
{
    tkui_status status = tab_check(view);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (index < -1 || index >= view->state.tab_view.count)
    {
        return tkui_sdl_app_remember(view->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (index == view->state.tab_view.current)
    {
        return TKUI_OK;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = view->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, view);
        tkui_tab_view_state previous = view->state.tab_view;
        tkui_widget *focused;
        tkui_widget *old =
            previous.current >= 0 ? tkui_tab_view_get_item(view, previous.current) : NULL;
        tkui_widget *next = index >= 0 ? tkui_tab_view_get_item(view, index) : NULL;
        tkui_sdl_app_sdk_guard guard;
        int restore_focus = 0;
        tkui_sdl_app_dispatch_begin(app);
        if (old)
        {
            tkui_sdl_app_data_drag_cancel_branch(old);
        }
        if (view->state.dead || window->state.dead ||
            view->state.tab_view.current != previous.current ||
            view->state.tab_view.count != previous.count ||
            (index >= 0 && tkui_tab_view_get_item(view, index) != next) ||
            (previous.current >= 0 && tkui_tab_view_get_item(view, previous.current) != old))
        {
            /* The embedded callback has already changed the documents: do not apply the outdated option. */
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        previous = view->state.tab_view;
        focused =
            (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, window->input.focused);
        for (; focused; focused = focused->state.parent)
        {
            if (focused == old)
            {
                restore_focus = 1;
                break;
            }
        }
        guard = tkui_sdl_app_sdk_enter(app);
        view->state.tab_view.current = view->state.tab_view.focus = index;
        view->tab->reveal = 1;
        status = tab_publish(view, window);
        if (status != TKUI_OK)
        {
            view->state.tab_view = previous;
            view->tab->reveal = 0;
        }
        else
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
            status = tkui_sdl_app_refresh_input(window);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK && !view->state.dead)
        {
            if (restore_focus)
            {
                tkui_focus(view);
            }
            if (!view->state.dead && view->state.tab_view.current == index)
            {
                /* Loss of focus could select another document; obsolete CHANGE is not sent. */
                tkui_sdl_app_value_event(view, TKUI_CHANGE, index);
            }
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Finds a page without public validation when changing tree links.
 * @param view The retained TabView of the UI thread is not NULL.
 * @param index Non-negative index; negative means no page.
 * @return Borrowing page or NULL out of list; no memory allocated.
 */
static tkui_widget *tab_at(tkui_widget *view, int index)
{
    tkui_widget *page = view->state.first_child;
    if (index < 0)
    {
        return NULL;
    }
    while (page && index > 0)
    {
        page = page->state.next;
        --index;
    }
    return page;
}

/**
 * @brief Disconnects or inserts a single page, keeping the parent for the collector.
 * @param view The retained TabView of the UI thread is not NULL.
 * @param page The live page of this container is not NULL.
 * @param index Page position in the current list or insertion position 0..length of the list.
 * @param insert Zero disconnects, non-zero inserts the disconnected page.
 * @return Returns nothing; first/last/next are negotiated, count changes the calling operation.
 */
static void tab_link(tkui_widget *view, tkui_widget *page, int index, int insert)
{
    tkui_widget *previous = tab_at(view, index - 1);
    tkui_widget **link = previous ? &previous->state.next : &view->state.first_child;
    if (insert)
    {
        page->state.next = *link;
        *link = page;
        if (!page->state.next)
        {
            view->state.last_child = page;
        }
    }
    else
    {
        *link = page->state.next;
        if (view->state.last_child == page)
        {
            view->state.last_child = previous;
        }
        page->state.next = NULL;
    }
}

/**
 * @brief Recalculates the index after one page is moved, while preserving service objectives.
 * @param index Old index or negative service goal.
 * @param from The base allowable index.
 * @param to The final index allowed after the port.
 * @return A new index of the same document or a negative target.
 */
static int tab_moved_index(int index, int from, int to)
{
    if (index == from)
    {
        return to;
    }
    if (from < to && index > from && index <= to)
    {
        return index - 1;
    }
    if (to < from && index >= to && index < from)
    {
        return index + 1;
    }
    return index;
}

/**
 * @brief Returns a numeric string event with independent value/index outside the SDK guard.
 * @param view The retained live TabView UI thread is not NULL.
 * @param type REORDERED, ADD_REQUESTED or CLOSE_REQUESTED.
 * @param value The source document index or zero for ADD.
 * @param index End/close index or -1 for ADD.
 * @return Returns nothing; the handler may change the tree or close the window.
 */
static void tab_event(tkui_widget *view, tkui_event_type type, int value, int index)
{
    tkui_app *app = view->state.app;
    tkui_binding *binding = view->state.binding;
    if (binding && binding->handler_utf8)
    {
        tkui_event_utf8 event = { 0 };
        event.type = type;
        event.source = view;
        event.value = value;
        event.index = index;
        tkui_events_dispatch_utf8(&app->state.dispatch_depth, binding, &event);
    }
    else if (binding && binding->handler)
    {
        tkui_event event = { 0 };
        event.type = type;
        event.source = view;
        event.value = value;
        event.index = index;
        tkui_events_dispatch(&app->state.dispatch_depth, binding, &event);
    }
}
#endif

/**
 * @brief Atomically repositions the SDL page, keeping the selected document and focus.
 * @param view Borrowed TabView UI thread, not NULL.
 * @param from Source index 0..count-1, including hidden/disabled pages.
 * @param to The target index is in the same range; can_reorder does not restrict the programming API.
 * @return OK or error; failure to prepare preserves order, state, geometry and frame.
 */
tkui_status tkui_tab_view_move_item(tkui_widget *view, int from, int to)
{
    tkui_status status = tab_check(view);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (from < 0 || to < 0 || from >= view->state.tab_view.count ||
        to >= view->state.tab_view.count)
    {
        return tkui_sdl_app_remember(view->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (from == to)
    {
        return TKUI_OK;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = view->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, view);
        tkui_widget *page = tab_at(view, from);
        tkui_tab_view_state previous = view->state.tab_view;
        tkui_sdl_app_sdk_guard guard;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        tab_link(view, page, from, 0);
        tab_link(view, page, to, 1);
        view->state.tab_view.current = tab_moved_index(previous.current, from, to);
        view->state.tab_view.focus = tab_moved_index(previous.focus, from, to);
        /* Old pointer indexes should not refer to another document after the migration. */
        view->state.tab_view.hover = view->state.tab_view.pressed = TKUI_CORE_TAB_NONE;
        view->state.tab_view.hover_close = view->state.tab_view.pressed_close = 0;
        view->state.tab_view.dragging = view->state.tab_view.key_pressed = 0;
        view->tab->reveal = 1;
        status = tab_publish(view, window);
        if (status != TKUI_OK)
        {
            tab_link(view, page, to, 0);
            tab_link(view, page, from, 1);
            view->state.tab_view = previous;
            view->tab->reveal = 0;
        }
        else
        {
            view->state.pressed = 0;
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
            status = tkui_sdl_app_refresh_input(window);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK && !view->state.dead)
        {
            tab_event(view, TKUI_TAB_REORDERED, from, to);
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Cancels the page move and passes the deleted subtree to the deferred collector.
 * @param view Borrowed TabView UI thread, not NULL.
 * @param index The index of the deleted page is 0..count-1; closable does not limit the software API.
 * @return OK or error; failing to prepare saves the page, its editors, and the current frame.
 */
tkui_status tkui_tab_view_remove_item(tkui_widget *view, int index)
{
    tkui_status status = tab_check(view);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (index < 0 || index >= view->state.tab_view.count)
    {
        return tkui_sdl_app_remember(view->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = view->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, view);
        tkui_widget *page = tab_at(view, index);
        tkui_widget *focused;
        tkui_tab_view_state previous;
        tkui_sdl_app_sdk_guard guard;
        int restore_focus = 0, current, changed;
        tkui_sdl_app_dispatch_begin(app);
        tkui_sdl_app_data_drag_cancel_branch(page);
        if (view->state.dead || window->state.dead || page->state.dead ||
            tab_at(view, index) != page)
        {
            /* Undo can re-delete or move the page; hold protects the handle. */
            return tkui_sdl_app_dispatch_end(app, TKUI_OK);
        }
        previous = view->state.tab_view;
        focused =
            (tkui_widget *)tkui_core_tree_find(&tkui_sdl_app_tree, window, window->input.focused);
        for (; focused; focused = focused->state.parent)
        {
            if (focused == page)
            {
                restore_focus = 1;
                break;
            }
        }
        guard = tkui_sdl_app_sdk_enter(app);
        tab_link(view, page, index, 0);
        --view->state.tab_view.count;
        current = previous.current;
        if (!view->state.tab_view.count)
        {
            current = -1;
        }
        else if (current > index)
        {
            --current;
        }
        else if (current == index && current == view->state.tab_view.count)
        {
            --current;
        }
        changed = current != previous.current || previous.current == index;
        view->state.tab_view.current = view->state.tab_view.focus = current;
        view->state.tab_view.hover = view->state.tab_view.pressed = TKUI_CORE_TAB_NONE;
        view->state.tab_view.hover_close = view->state.tab_view.pressed_close = 0;
        view->state.tab_view.dragging = view->state.tab_view.key_pressed = 0;
        view->tab->reveal = 1;
        status = tab_publish(view, window);
        if (status != TKUI_OK)
        {
            tab_link(view, page, index, 1);
            view->state.tab_view = previous;
            view->tab->reveal = 0;
        }
        else
        {
            /* Until the first callback, the branch is excluded from resolve; the SDK is released after dispatch. */
            view->state.pressed = 0;
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
            status = tkui_sdl_app_retire_subtree(page);
        }
        tkui_sdl_app_sdk_leave(app, guard);
        if (status == TKUI_OK && !view->state.dead)
        {
            if (restore_focus)
            {
                tkui_focus(view);
            }
            if (!view->state.dead && changed && view->state.tab_view.current == current)
            {
                tkui_sdl_app_value_event(view, TKUI_CHANGE, current);
            }
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Reads the local availability of the header regardless of the page selection.
 * @param context Borrowed TabView UI thread, not NULL.
 * @param index The allowed index is 0..count-1.
 * @return 1 for visible enabled page, otherwise 0; no memory is allocated.
 */
static int tab_available(const void *context, int index)
{
    const tkui_widget *view = (const tkui_widget *)context;
    const tkui_widget *page = view->state.first_child;
    while (page && index > 0)
    {
        page = page->state.next;
        --index;
    }
    return index == 0 && page && page->state.visible && page->state.enabled;
}

void tkui_sdl_app_tab_cancel(tkui_widget *node)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_tab_view_state *state = &node->state.tab_view;
    if (node->state.pressed || state->key_pressed || window->input.captured == node->state.id)
    {
        ++node->tab->input_serial;
    }
    state->pressed = TKUI_CORE_TAB_NONE;
    state->pressed_close = state->key_pressed = state->dragging = 0;
    node->state.pressed = 0;
    node->tab->pressed_id = 0;
    node->tab->repeat_at = 0;
    node->tab->repeat_inside = 0;
    if (window->input.captured == node->state.id)
    {
        int native_capture = window->input.native_capture;
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(node->state.app);
        window->input.captured = 0;
        window->input.native_capture = 0;
        if (native_capture)
        {
            tkui_sdl_window_capture_pointer(window->native, 0);
        }
        tkui_sdl_app_sdk_leave(node->state.app, guard);
    }
}

/**
 * @brief Checks part of the track against SDL coordinates and the current CPU snapshot.
 * @param node The held TabView with the finished snapshot is not NULL.
 * @param window The owner window with the current size, not NULL.
 * @param x Horizontal coordinate in SDL units.
 * @param y Vertical coordinate in SDL units.
 * @param close Mandatory output of the closing sign, reset on failure.
 * @return Index, purpose, or NONE; inaccessible headers are excluded.
 */
static int tab_hit(tkui_widget *node, tkui_window *window, float x, float y, int *close)
{
    int32_t px, py;
    *close = 0;
    if (!tkui_core_point_to_pixels(x,
                                   y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &px,
                                   &py))
    {
        return TKUI_CORE_TAB_NONE;
    }
    return tkui_sdl_tab_view_hit(node->tab->view, px, py, close);
}

/**
 * @brief Atomically scrolls the bar, saving the document and keyboard target.
 * @param node Retained available TabView UI thread, not NULL.
 * @param window The window owner held, not NULL.
 * @param position New non-negative offset in physical pixels, limited by caller.
 * @return OK or preparation error; failure saves scroll, snapshot and geometry.
 */
static tkui_status tab_scroll_to(tkui_widget *node, tkui_window *window, int position)
{
    int previous = node->state.tab_view.scroll;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    if (position == previous)
    {
        return TKUI_OK;
    }
    guard = tkui_sdl_app_sdk_enter(node->state.app);
    node->state.tab_view.scroll = position;
    /* When scrolling the headers, the page content retains its size and position. */
    status = tab_publish_strip(node, window);
    if (status != TKUI_OK)
    {
        node->state.tab_view.scroll = previous;
    }
    else
    {
        tab_invalidate_strip(node, window);
    }
    tkui_sdl_app_sdk_leave(node->state.app, guard);
    return status;
}

/**
 * @brief Performs the previous arrow step 120 DIP with saturation by the current viewport.
 * @param node Retained available TabView UI thread, not NULL.
 * @param window Owner window held, not NULL; receiving a preparation error.
 * @param direction -1 for left arrow, 1 for right arrow.
 * @return 1 if further scrolling is possible after a successful step, otherwise 0.
 */
static int tab_scroll_step(tkui_widget *node, tkui_window *window, int direction)
{
    tkui_tab_layout metrics;
    int scroll, maximum;
    int64_t position;
    tkui_sdl_tab_view_metrics(node->tab->view, &metrics, &scroll);
    maximum = metrics.total_width - (metrics.viewport.right - metrics.viewport.left);
    if (maximum < 0)
    {
        maximum = 0;
    }
    position = (int64_t)scroll + direction * (int64_t)tkui_sdl_app_px(window, 120);
    position = position < 0 ? 0 : position > maximum ? maximum : position;
    window->input_status = tab_scroll_to(node, window, (int)position);
    return window->input_status == TKUI_OK && (direction < 0 ? position > 0 : position < maximum);
}

/**
 * @brief Supports re-running of the shooter over the one-time deadline of the common runner.
 * @param node A retained TabView UI thread with a current hover, not NULL.
 * @param window The window owner held, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional closest expiration, NULL skips the record.
 * @return Returns nothing; exiting the arrow and the range limit stop the repeat.
 */
static void tab_repeat(tkui_widget *node, tkui_window *window, uint64_t now, uint64_t *deadline)
{
    tkui_sdl_app_tab *resource = node->tab;
    tkui_tab_view_state *state = &node->state.tab_view;
    int inside =
        node->state.pressed && window->input.captured == node->state.id &&
        (state->pressed == TKUI_CORE_TAB_PREVIOUS || state->pressed == TKUI_CORE_TAB_NEXT) &&
        state->hover == state->pressed;
    if (!inside)
    {
        resource->repeat_at = 0;
    }
    else if (!resource->repeat_inside)
    {
        tkui_tab_layout metrics;
        int scroll, maximum;
        tkui_sdl_tab_view_metrics(resource->view, &metrics, &scroll);
        maximum = metrics.total_width - (metrics.viewport.right - metrics.viewport.left);
        if (state->pressed == TKUI_CORE_TAB_PREVIOUS ? scroll > 0 : scroll < maximum)
        {
            resource->repeat_at = now <= UINT64_MAX - 500 ? now + 500 : UINT64_MAX;
        }
    }
    resource->repeat_inside = inside;
    if (resource->repeat_at && resource->repeat_at <= now)
    {
        /* Don't catch up on missed tics: one step per awakening, no burst of allocations. */
        resource->repeat_at = 0;
        if (tab_scroll_step(node, window, state->pressed == TKUI_CORE_TAB_PREVIOUS ? -1 : 1))
        {
            resource->repeat_at = now <= UINT64_MAX - 100 ? now + 100 : UINT64_MAX;
        }
        tkui_sdl_app_remember(node->state.app, window->input_status);
    }
    if (resource->repeat_at && deadline && resource->repeat_at < *deadline)
    {
        *deadline = resource->repeat_at;
    }
}

/**
 * @brief Updates the tab bar transitions and the scroll reset time.
 * @param node Borrowed TabView with live resources, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline Optional minimum time for next frame in milliseconds.
 * @param reset A non-zero value discards the input and immediately ends the transitions.
 * @return A non-zero value when active animation of the bar headers or buttons.
 */
int tkui_sdl_app_tab_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset)
{
    tkui_sdl_app_tab *resource = node->tab;
    tkui_tab_view_state *state = &node->state.tab_view;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    int available, active, pressed;
    if (!resource->view)
    {
        return 0;
    }
    available = !node->state.dead && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    state->hover_close = 0;
    state->hover = available && node->state.hover && window->input.pointer_valid
                       ? tab_hit(node,
                                 window,
                                 window->input.pointer_x,
                                 window->input.pointer_y,
                                 &state->hover_close)
                       : TKUI_CORE_TAB_NONE;
    if (!available || reset ||
        (!state->key_pressed &&
         (window->input.captured != node->state.id || state->pressed == TKUI_CORE_TAB_NONE)) ||
        (state->pressed >= 0 && (!tab_available(node, state->pressed) ||
                                 (resource->pressed_id &&
                                  tab_at(node, state->pressed)->state.id != resource->pressed_id))))
    {
        tkui_sdl_app_tab_cancel(node);
    }
    if (!available || reset)
    {
        resource->wheel_x = resource->wheel_y = 0;
    }
    tab_repeat(node, window, now, deadline);
    pressed = state->key_pressed ||
                      (state->hover == state->pressed && state->hover_close == state->pressed_close)
                  ? state->pressed
                  : TKUI_CORE_TAB_NONE;
    active = tkui_sdl_tab_view_motion(resource->view,
                                      state->hover,
                                      state->hover_close,
                                      pressed,
                                      state->pressed_close,
                                      available,
                                      !reset && node->state.app->state.animate_controls,
                                      (uint32_t)now);
    if (active || resource->motion_active || reset)
    {
        tab_invalidate_strip(node, window);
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

/**
 * @brief Publishes a new focus bar with the title expanded without selecting a document.
 * @param view A TabView held outside the SDK guard, not NULL.
 * @param target The valid available index is NONE or ADD.
 * @param window The held window of the UI thread owner, not NULL.
 * @return OK or preparation error; if failed, the previous focus, scroll and frame are retained.
 */
static tkui_status tab_focus(tkui_widget *view, int target, tkui_window *window)
{
    tkui_app *app = view->state.app;
    tkui_tab_view_state previous = view->state.tab_view;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    if (target == previous.focus)
    {
        return TKUI_OK;
    }
    guard = tkui_sdl_app_sdk_enter(app);
    view->state.tab_view.focus = target;
    view->state.tab_view.key_pressed = 0;
    view->state.tab_view.pressed = TKUI_CORE_TAB_NONE;
    view->tab->reveal = 2;
    status = tab_publish_strip(view, window);
    if (status != TKUI_OK)
    {
        view->state.tab_view = previous;
        view->tab->reveal = 0;
    }
    else
    {
        view->state.pressed = 0;
        status = tkui_sdl_app_refresh_input(window);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return status;
}

/**
 * @brief Performs keyboard navigation and queries of the selected document.
 * @param node Available TabView held outside SDK guard, not NULL.
 * @param event Borrowing KEY_DOWN/KEY_UP snapshot, not NULL.
 * @param window Window held, not NULL; gets a preparation error in input_status.
 * @return 1 for absorbed command, otherwise 0; activation is performed on DOWN without autorepeat.
 */
static int tab_key(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_tab_view_state *state = &node->state.tab_view;
    int control = (event->modifiers & TKUI_SDL_MOD_CONTROL) != 0;
    if (event->type == TKUI_SDL_EVENT_KEY_UP)
    {
        if ((uint32_t)state->key_pressed == event->key && state->key_pressed)
        {
            state->key_pressed = 0;
            state->pressed = TKUI_CORE_TAB_NONE;
            node->state.pressed = 0;
            return 1;
        }
        return control && (event->key == TKUI_SDL_KEY_TAB || event->key == TKUI_SDL_KEY_F4);
    }
    if (event->modifiers & (TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER))
    {
        return 0;
    }
    if (control && event->key == TKUI_SDL_KEY_TAB)
    {
        int target = tkui_core_tab_next_enabled(state->count,
                                                state->current,
                                                event->modifiers & TKUI_SDL_MOD_SHIFT ? -1 : 1,
                                                1,
                                                tab_available,
                                                node);
        window->input_status = tkui_tab_view_set_current_index(node, target);
        return 1;
    }
    if (control && event->key == TKUI_SDL_KEY_F4)
    {
        tkui_widget *page = tab_at(node, state->current);
        if (!event->repeat && page && page->state.enabled && page->state.tab_view.closable)
        {
            tab_event(node, TKUI_TAB_CLOSE_REQUESTED, state->current, state->current);
        }
        return 1;
    }
    if (control)
    {
        return 0;
    }
    if (event->key == TKUI_SDL_KEY_LEFT || event->key == TKUI_SDL_KEY_RIGHT ||
        event->key == TKUI_SDL_KEY_HOME || event->key == TKUI_SDL_KEY_END)
    {
        tkui_tab_navigation navigation = event->key == TKUI_SDL_KEY_LEFT    ? TKUI_TAB_NAV_PREVIOUS
                                         : event->key == TKUI_SDL_KEY_RIGHT ? TKUI_TAB_NAV_NEXT
                                         : event->key == TKUI_SDL_KEY_HOME  ? TKUI_TAB_NAV_HOME
                                                                            : TKUI_TAB_NAV_END;
        int target = tkui_core_tab_focus_target(state, navigation, tab_available, node);
        window->input_status = tab_focus(node, target, window);
        return 1;
    }
    if (event->key == TKUI_SDL_KEY_ENTER || event->key == ' ')
    {
        if (!event->repeat && !state->key_pressed &&
            ((state->focus == TKUI_CORE_TAB_ADD && state->add_visible) ||
             (state->focus >= 0 && tab_available(node, state->focus))))
        {
            tkui_tab_view_state previous = *state;
            int previous_pressed = node->state.pressed;
            state->key_pressed = (int)event->key;
            state->pressed = state->focus;
            state->pressed_close = 0;
            node->state.pressed = 1;
            if (state->focus == TKUI_CORE_TAB_ADD)
            {
                tab_event(node, TKUI_TAB_ADD_REQUESTED, 0, -1);
            }
            else
            {
                window->input_status = tkui_tab_view_set_current_index(node, state->focus);
                if (window->input_status != TKUI_OK && !node->state.dead)
                {
                    *state = previous;
                    node->state.pressed = previous_pressed;
                }
            }
        }
        return 1;
    }
    if (event->key == TKUI_SDL_KEY_ESCAPE &&
        (state->key_pressed || window->input.captured == node->state.id))
    {
        tkui_sdl_app_tab_cancel(node);
        return 1;
    }
    return 0;
}

/**
 * @brief Only scrolls the strip, accumulating fractional steps separately for each axis.
 * @param node Retained available TabView UI thread, not NULL.
 * @param event Borrowed WHEEL snapshot; infinite delta is ignored.
 * @param window Owner window held, not NULL; receiving a preparation error.
 * @return 1 when processing inside the overflow lane, otherwise 0 for the ScrollView parent.
 */
static int tab_wheel(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_tab_layout metrics;
    double rx = node->tab->wheel_x, ry = node->tab->wheel_y;
    int scroll, maximum, position;
    int32_t x, y;
    if (!tkui_core_number_finite(event->delta_x) || !tkui_core_number_finite(event->delta_y) ||
        !tkui_core_point_to_pixels(event->x,
                                   event->y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &x,
                                   &y))
    {
        return 0;
    }
    tkui_sdl_tab_view_metrics(node->tab->view, &metrics, &scroll);
    if (!metrics.overflow || !tkui_core_rect_contains(&metrics.strip, x, y))
    {
        return 0;
    }
    maximum = metrics.total_width - (metrics.viewport.right - metrics.viewport.left);
    position =
        tkui_scroll_wheel_axis(event->delta_x, &rx, scroll, maximum, tkui_sdl_app_px(window, 120));
    position = tkui_scroll_wheel_axis(
        -event->delta_y, &ry, position, maximum, tkui_sdl_app_px(window, 120));
    window->input_status = tab_scroll_to(node, window, position);
    if (window->input_status == TKUI_OK)
    {
        node->tab->wheel_x = rx;
        node->tab->wheel_y = ry;
    }
    return 1;
}

/**
 * @brief Selects the tab when clicked and allows repositioning when the mouse threshold is reached.
 * @param node Available TabView held outside SDK guard, not NULL.
 * @param event A borrowed pointer snapshot, not NULL; only the left button and MOVE are used.
 * @param window Owner window held, not NULL; receiving a preparation error.
 * @return 1 for left lane button, otherwise 0; callbacks may remove the source.
 */
static int tab_pointer(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    tkui_tab_view_state *state = &node->state.tab_view;
    int close, target;
    if (event->type == TKUI_SDL_EVENT_POINTER_MOVE)
    {
        if (window->input.captured == node->state.id && state->pressed >= 0 &&
            !state->pressed_close && state->can_reorder)
        {
            int32_t x, y;
            if (tkui_core_point_to_pixels(event->x,
                                          event->y,
                                          window->size.width,
                                          window->size.height,
                                          window->size.pixel_width,
                                          window->size.pixel_height,
                                          &x,
                                          &y))
            {
                int64_t dx = (int64_t)x - state->drag_x;
                int64_t dy = (int64_t)y - state->drag_y;
                int64_t width = node->state.app->preferences.drag_width;
                int64_t height = node->state.app->preferences.drag_height;
                /* The threshold of each axis is set in physical pixels; its boundary begins with a gesture. */
                if (dx <= -width || dx >= width || dy <= -height || dy >= height)
                {
                    state->dragging = 1;
                }
                target = tab_hit(node, window, event->x, event->y, &close);
                if (state->dragging &&
                    (target == TKUI_CORE_TAB_PREVIOUS || target == TKUI_CORE_TAB_NEXT))
                {
                    tab_scroll_step(node, window, target == TKUI_CORE_TAB_PREVIOUS ? -1 : 1);
                }
            }
        }
        return 0;
    }
    if ((event->type != TKUI_SDL_EVENT_POINTER_DOWN && event->type != TKUI_SDL_EVENT_POINTER_UP) ||
        event->button != TKUI_SDL_BUTTON_LEFT)
    {
        return 0;
    }
    target = tab_hit(node, window, event->x, event->y, &close);
    if (event->type == TKUI_SDL_EVENT_POINTER_UP)
    {
        int origin = state->pressed;
        tkui_widget *source = origin >= 0 ? tab_at(node, origin) : NULL;
        int dragging = state->dragging;
        int reorder = dragging && state->can_reorder && source && target >= 0 &&
                      source->state.id == node->tab->pressed_id &&
                      window->input.captured == node->state.id;
        int activate = window->input.captured == node->state.id && node->state.pressed &&
                       target == state->pressed && close == state->pressed_close;
        tkui_widget *page = target >= 0 ? tab_at(node, target) : NULL;
        activate = activate && (target < 0 || (page && page->state.id == node->tab->pressed_id));
        tkui_sdl_app_tab_cancel(node);
        if (reorder)
        {
            window->input_status = tkui_tab_view_move_item(node, origin, target);
        }
        else if (!dragging && activate && target >= 0 && close && page->state.tab_view.closable)
        {
            tab_event(node, TKUI_TAB_CLOSE_REQUESTED, target, target);
        }
        else if (!dragging && activate && target == TKUI_CORE_TAB_ADD)
        {
            tab_event(node, TKUI_TAB_ADD_REQUESTED, 0, -1);
        }
    }
    else if (target != TKUI_CORE_TAB_NONE)
    {
        tkui_app *app = node->state.app;
        tkui_widget *page = target >= 0 ? tab_at(node, target) : NULL;
        tkui_widget_id page_id = page ? page->state.id : 0;
        uint64_t serial;
        tkui_sdl_app_sdk_guard guard;
        tkui_sdl_app_tab_cancel(node);
        serial = ++node->tab->input_serial;
        if (node->state.focus_policy & TKUI_FOCUS_CLICK)
        {
            tkui_focus(node);
        }
        if (node->state.dead || serial != node->tab->input_serial ||
            !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
            !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) ||
            ((node->state.focus_policy & TKUI_FOCUS_CLICK) &&
             window->input.focused != node->state.id))
        {
            return 1;
        }
        /* Losing the focus of a child editor could replace headings or geometry. */
        if (tab_hit(node, window, event->x, event->y, &close) != target ||
            (page_id &&
             (!tab_available(node, target) || tab_at(node, target)->state.id != page_id)))
        {
            return 1;
        }
        if (target >= 0 && !close)
        {
            window->input_status = tkui_tab_view_set_current_index(node, target);
        }
        if (window->input_status != TKUI_OK || node->state.dead ||
            serial != node->tab->input_serial ||
            !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
            !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) ||
            (page_id &&
             (!tab_available(node, target) || tab_at(node, target)->state.id != page_id)) ||
            (window->input.captured && window->input.captured != node->state.id))
        {
            return 1;
        }
        guard = tkui_sdl_app_sdk_enter(app);
        if (target >= 0 || target == TKUI_CORE_TAB_ADD)
        {
            state->focus = target;
            tkui_sdl_tab_view_set_focus(node->tab->view, target);
        }
        state->pressed = target;
        state->pressed_close = close;
        node->tab->pressed_id = page_id;
        /* The start drag is stored in physical pixels as the system adapter threshold. */
        tkui_core_point_to_pixels(event->x,
                                  event->y,
                                  window->size.width,
                                  window->size.height,
                                  window->size.pixel_width,
                                  window->size.pixel_height,
                                  &state->drag_x,
                                  &state->drag_y);
        node->state.pressed = 1;
        window->input.captured = node->state.id;
        window->input.native_capture =
            tkui_sdl_window_capture_pointer(window->native, 1) == TKUI_SDL_OK;
        tkui_sdl_app_sdk_leave(app, guard);
        if (target == TKUI_CORE_TAB_PREVIOUS || target == TKUI_CORE_TAB_NEXT)
        {
            int more = tab_scroll_step(node, window, target == TKUI_CORE_TAB_PREVIOUS ? -1 : 1);
            uint64_t now = tkui_sdl_ticks();
            node->tab->repeat_inside = 1;
            node->tab->repeat_at = more && now <= UINT64_MAX - 500 ? now + 500 : 0;
        }
    }
    return 1;
}

/**
 * @brief Deliver input to the tab bar and refresh its drawing after processing.
 * @param node The held TabView UI thread with tab resources is not NULL.
 * @param notice The type of router notification.
 * @param event An SDL borrowed event or NULL for status notification.
 * @param window The component window under the router protection, not NULL.
 * @return The unit for the processed event, otherwise zero.
 */
int tkui_sdl_app_tab_notify(tkui_widget *node,
                            tkui_sdl_input_notice notice,
                            const tkui_sdl_event *event,
                            tkui_window *window)
{
    tkui_app *app = node->state.app;
    tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
    int handled = 0;
    tkui_sdl_app_sdk_leave(app, released);
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        tkui_sdl_app_tab_cancel(node);
    }
    else if (notice == TKUI_SDL_INPUT_FOCUS_GAINED)
    {
        int target = node->state.tab_view.focus;
        if ((target >= 0 && !tab_available(node, target)) ||
            (target == TKUI_CORE_TAB_ADD && !node->state.tab_view.add_visible) ||
            target == TKUI_CORE_TAB_NONE)
        {
            target = tkui_core_tab_focus_target(
                &node->state.tab_view, TKUI_TAB_NAV_HOME, tab_available, node);
        }
        /* Getting focus does not allocate memory: the first keyboard move will unfold the header. */
        if (tkui_sdl_tab_view_set_focus(node->tab->view, target) == TKUI_OK)
        {
            node->state.tab_view.focus = target;
        }
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event &&
             (event->type == TKUI_SDL_EVENT_KEY_DOWN || event->type == TKUI_SDL_EVENT_KEY_UP))
    {
        handled = tab_key(node, event, window);
    }
    else if (notice == TKUI_SDL_INPUT_EVENT && event)
    {
        handled = event->type == TKUI_SDL_EVENT_WHEEL ? tab_wheel(node, event, window)
                                                      : tab_pointer(node, event, window);
    }
    if (!node->state.dead)
    {
        tkui_sdl_app_tab_motion(node, tkui_sdl_ticks(), NULL, 0);
        tab_invalidate_strip(node, window);
    }
    tkui_sdl_app_sdk_leave(app, previous);
    return handled;
}
#endif
