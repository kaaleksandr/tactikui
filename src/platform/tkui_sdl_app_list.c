/** @file tkui_sdl_app_list.c @brief Ownership of the SDL ListView/ListBox model and snapshots. */
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_hit.h>
#include <SDL3/SDL.h>
#include <string.h>

/**
 * @brief Moves only the already issued IDs, keeping them when changing the selection and text.
 * @param list A live published list of UI threads, not NULL.
 * @param operation The code of a successful list operation.
 * @param index Position of the changed line, insertion rounded by the list borders.
 * @param sorted_ids Passed array ID after sorting or NULL.
 * @return Returns nothing. When growth fails, the system tree gets fresh IDs.
 */
void tkui_sdl_app_list_semantic_commit(tkui_sdl_app_list *list,
                                       int operation,
                                       int index,
                                       uint64_t *sorted_ids)
{
    if (operation == 8)
    {
        tkui_free(list->semantic_columns);
        list->semantic_columns = NULL;
        list->semantic_column_count = 0;
    }
    if (!list->semantic_rows)
    {
        tkui_free(sorted_ids);
        return;
    }
    if (operation == 22 || operation == 3)
    {
        tkui_free(list->semantic_rows);
        list->semantic_rows = sorted_ids;
    }
    else if (operation == 0)
    {
        uint64_t *ids = tkui_alloc((size_t)list->model.count * sizeof(*ids));
        if (ids)
        {
            index = index < 0
                        ? 0
                        : (index > list->semantic_row_count ? list->semantic_row_count : index);
            memcpy(ids, list->semantic_rows, (size_t)index * sizeof(*ids));
            ids[index] = 0;
            memcpy(ids + index + 1,
                   list->semantic_rows + index,
                   (size_t)(list->semantic_row_count - index) * sizeof(*ids));
        }
        tkui_free(list->semantic_rows);
        list->semantic_rows = ids;
    }
    else if (operation == 2)
    {
        memmove(list->semantic_rows + index,
                list->semantic_rows + index + 1,
                (size_t)(list->semantic_row_count - index - 1) * sizeof(*list->semantic_rows));
        if (!list->model.count)
        {
            tkui_free(list->semantic_rows);
            list->semantic_rows = NULL;
        }
    }
    list->semantic_row_count = list->semantic_rows ? list->model.count : 0;
}

/**
 * @brief Releases snapshots, model and thinned selection without user callbacks.
 * @param list Ownership to be transferred or NULL.
 * @return OK or session stop error; if the session fails, resources are saved for retry.
 */
tkui_status tkui_sdl_app_list_destroy(tkui_sdl_app_list *list)
{
    if (list)
    {
        tkui_status status = tkui_sdl_edit_session_destroy(list->search_session);
        if (status != TKUI_OK)
        {
            return status;
        }
        tkui_sdl_list_view_destroy(list->view);
        tkui_sdl_list_view_destroy(list->pending);
        tkui_core_list_model_dispose(&list->model);
        tkui_free(list->semantic_rows);
        tkui_free(list->semantic_columns);
        tkui_free(list->semantic_source_rows);
        tkui_free(list->source_selected);
        tkui_free(list->edit_original);
        tkui_free(list);
    }
    return TKUI_OK;
}

/**
 * @brief Passes text input to the list only when the focus of the active window is available.
 * @param node Live list under SDK guard, not NULL.
 * @param window Borrowed list window, not NULL.
 * @return OK or session/area/cancel error; hidden inline session canceled with FINISHED.
 */
tkui_status tkui_sdl_app_list_text_update(tkui_widget *node, tkui_window *window)
{
    tkui_sdl_app_list *list = node->list;
    if (node->state.list.edit_active && !node->state.list.edit_busy &&
        (!list->edit_control->state.layout_placed ||
         !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
         !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL)))
    {
        tkui_app *app = node->state.app;
        tkui_status status;
        tkui_sdl_app_dispatch_begin(app);
        status = tkui_sdl_app_list_edit_finish(list->edit_control, 1);
        return tkui_sdl_app_dispatch_end(app, status);
    }
    int focused = node->state.layout_placed && !node->state.dead && window->input.keyboard_active &&
                  window->input.focused == node->state.id &&
                  tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                  tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    if (focused)
    {
        const tkui_core_rect *bounds = &node->state.layout_bounds;
        tkui_sdl_rect area = {
            bounds->left, bounds->top, bounds->right - bounds->left, bounds->bottom - bounds->top
        };
        tkui_status status = tkui_sdl_edit_session_area(list->search_session, &area, bounds->left);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    else
    {
        tkui_core_prefix_search_reset(&list->search);
        list->composing = 0;
    }
    return tkui_sdl_edit_session_focus(list->search_session, focused);
}

/**
 * @brief Creates an independent snapshot of the current placement and the selected theme properties.
 * @param node A live list with a list resource, not NULL.
 * @param theme Borrowed theme, not NULL.
 * @param style Borrowed style, not NULL.
 * @param scale Positive window scale.
 * @param high_contrast A non-zero value includes system colors.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or font/geometry/memory/source error; callback can close the owner.
 */
static tkui_status list_snapshot(tkui_widget *node,
                                 const tkui_theme *theme,
                                 const tkui_style *style,
                                 float scale,
                                 int high_contrast,
                                 tkui_sdl_list_view **result)
{
    tkui_sdl_list_view_options options = { 0 };
    tkui_status status;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    options.theme = theme;
    options.style = style;
    options.path = path && *path ? path : NULL;
    options.scale = scale;
    options.high_contrast = high_contrast;
    options.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    options.animate = node->state.app->state.animate_controls;
    options.alignment = (tkui_text_alignment)node->state.text_align;
    options.empty_text = node->text;
    options.details =
        node->state.kind == TKUI_LIST_VIEW && node->state.list.view == TKUI_LIST_VIEW_DETAILS;
    options.row_height = node->state.list.row_height;
    options.use_top = 1;
    options.top = node->state.list.top;
    options.scroll_x = node->state.list.left;
    options.reveal_active = node->list->reveal_active;
    options.reveal_index = node->list->reveal_index;
    options.width = 160;
    options.height = 120;
    if (node->state.layout_placed)
    {
        const tkui_core_rect *bounds = &node->state.layout_bounds;
        options.x = bounds->left;
        options.y = bounds->top;
        options.width = bounds->right - bounds->left;
        options.height = bounds->bottom - bounds->top;
        /* A null layout preserves the correct resource but does not draw the common clip. */
        if (options.width < 1)
        {
            options.width = 1;
        }
        if (options.height < 1)
        {
            options.height = 1;
        }
    }
    status = node->state.list.source_active
                 ? tkui_sdl_app_list_source_view(node, &options, result)
                 : tkui_sdl_list_view_create(&node->list->model, &options, result);
    if (status == TKUI_OK)
    {
        /* Changing the selection/style continues the animation from the previous portion, not from zero. */
        tkui_sdl_list_view_copy_motion(*result, node->list->view);
    }
    return status;
}

/**
 * @brief Conciliates the status lines and capture header with the availability and deadline windows.
 * @param node The UI thread list node, not NULL; dead allowed before collector.
 * @param now The absolute monotonous time in milliseconds.
 * @param deadline Minimum time of next frame or NULL.
 * @param reset A non-zero value terminates transitions immediately.
 * @return 1 for active transition, otherwise 0; no allocations and individual timers.
 */
int tkui_sdl_app_list_motion(tkui_widget *node, uint64_t now, uint64_t *deadline, int reset)
{
    tkui_sdl_app_list *list = node->list;
    tkui_window *window;
    int available, active, header = -1;
    if (!list)
    {
        return 0;
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    available = !node->state.dead && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    if (!available || !node->state.hover)
    {
        node->state.list.hover = -1;
    }
    else if (window->input.pointer_valid)
    {
        int32_t x, y;
        tkui_sdl_list_hit hit;
        node->state.list.hover = -1;
        if (tkui_core_point_to_pixels(window->input.pointer_x,
                                      window->input.pointer_y,
                                      window->size.width,
                                      window->size.height,
                                      window->size.pixel_width,
                                      window->size.pixel_height,
                                      &x,
                                      &y))
        {
            tkui_sdl_list_view_hit(list->view, x, y, &hit);
            node->state.list.hover = hit.row;
            header = hit.header ? hit.column : -1;
        }
    }
    if (!available || !node->state.pressed || window->input.captured != node->state.id)
    {
        node->state.list.pressed = -1;
        node->state.list.pressed_header = -1;
        node->state.list.header_mode = 0;
    }
    tkui_sdl_list_view_headers(list->view,
                               header,
                               node->state.list.header_mode == TKUI_SDL_LIST_HEADER_DRAGGING
                                   ? -1
                                   : node->state.list.pressed_header,
                               node->state.list.sort_column,
                               node->state.list.sort_order);
    tkui_sdl_list_view_reorder(list->view,
                               node->state.list.header_mode == TKUI_SDL_LIST_HEADER_DRAGGING
                                   ? node->state.list.header_start_position
                                   : -1,
                               node->state.list.header_target_position);
    tkui_sdl_list_view_state(
        list->view, available, !reset && node->state.app->state.animate_controls);
    active = tkui_sdl_list_view_tick(
        list->view, node->state.list.hover, node->state.list.pressed, (uint32_t)now);
    if (active || list->motion_active || reset)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    list->motion_active = active;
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
 * @brief Prepares an independent pending with a new topic before changing committed resources.
 * @param node A live list, not NULL.
 * @param theme A resolved topic, not NULL, is copied.
 * @param scale Positive window scale.
 * @param high_contrast A non-zero value includes system colors.
 * @return OK or error; partial list frees the overall factory cleanup.
 */
tkui_status tkui_sdl_app_list_stage(tkui_widget *node,
                                    const tkui_theme *theme,
                                    float scale,
                                    int high_contrast)
{
    tkui_sdl_list_view *candidate = NULL;
    tkui_status status;
    if (!node->list)
    {
        node->list = (tkui_sdl_app_list *)tkui_alloc(sizeof(*node->list));
        if (!node->list)
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    status = list_snapshot(node, theme, &node->state.style, scale, high_contrast, &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_list_view_destroy(node->list->pending);
        node->list->pending = candidate;
        node->list->theme = *theme;
        node->list->style = node->state.style;
        node->list->scale = scale;
        node->list->high_contrast = high_contrast;
        node->list->staged = 1;
    }
    return status;
}

/**
 * @brief Prepares a candidate with agreed scroll axes, keeping committed on failure.
 * @param window A live owner of the scale, not NULL.
 * @param node A placed list, not NULL.
 * @return OK or error; outside the transaction, a successful snapshot is published immediately.
 */
tkui_status tkui_sdl_app_list_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_list *list = node->list;
    tkui_sdl_list_view *candidate = NULL;
    tkui_status status =
        list_snapshot(node,
                      list->staged ? &list->theme : &node->state.app->state.effective_theme,
                      list->staged ? &list->style : &node->state.style,
                      list->staged ? list->scale : window->size.display_scale,
                      list->staged ? list->high_contrast : node->state.app->state.high_contrast,
                      &candidate);
    if (status == TKUI_OK)
    {
        tkui_sdl_list_view **target = list->staged ? &list->pending : &list->view;
        tkui_sdl_list_view_destroy(*target);
        *target = candidate;
        if (!list->staged)
        {
            node->state.list.top = tkui_sdl_list_view_top(candidate);
            node->state.list.left = tkui_sdl_list_view_left(candidate);
        }
    }
    return status;
}

/**
 * @brief Publishes pending with both scroll axes or discards without callbacks.
 * @param node A live node, not NULL; list is allowed.
 * @param commit A non-zero value publishes pending.
 * @return Returns nothing; removes the transaction sign.
 */
void tkui_sdl_app_list_finish(tkui_widget *node, int commit)
{
    tkui_sdl_app_list *list = node->list;
    if (list)
    {
        if (commit && list->pending)
        {
            tkui_sdl_list_view_destroy(list->view);
            list->view = list->pending;
            node->state.list.top = tkui_sdl_list_view_top(list->view);
            node->state.list.left = tkui_sdl_list_view_left(list->view);
        }
        else
        {
            tkui_sdl_list_view_destroy(list->pending);
        }
        list->pending = NULL;
        list->staged = 0;
        list->reveal_active = 0;
    }
}

/**
 * @brief Returns the natural size of the list in physical pixels.
 * @param node A live list, not NULL.
 * @param width Not used; available width is either -1.
 * @param vertical A non-zero value requests height.
 * @param extent Mandatory output size.
 * @param context Unused. May be NULL.
 * @return OK; resources remain unchanged.
 */
tkui_status tkui_sdl_app_list_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    (void)width;
    (void)context;
    *extent = tkui_sdl_app_px(window, vertical ? 120 : 160);
    return TKUI_OK;
}

/**
 * @brief Measures the full caption without the colons and releases temporary captions.
 * @param font Borrowing font before return, not NULL.
 * @param text Strict UTF-8, not NULL; not retained after return.
 * @param width Required output of physical pixels, saved in case of error.
 * @return OK or text/memory error; font not released.
 */
static tkui_status list_text_width(tkui_text_font *font, const char *text, int *width)
{
    tkui_label_model *model = NULL;
    tkui_caption_view *caption = NULL;
    int height;
    tkui_status status = tkui_label_model_create(text, &model);
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_create(model, font, &caption);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_measure(caption, width, &height);
    }
    tkui_caption_view_destroy(caption);
    tkui_label_model_destroy(model);
    return status;
}

/**
 * @brief Sets the width of the column; the external source is read only in the visible range.
 * @param node Live ListView under lifetime/SDK guard, not NULL.
 * @param column The verified index of the created column.
 * @param mode HEADER/CONTENT/HEADER_AND_CONTENT.
 * @param width Mandatory DIP output 1..16000, saved in case of error.
 * @return OK or text/memory/lifetime error; temporary resources are always released.
 */
tkui_status tkui_sdl_app_list_autosize(tkui_widget *node,
                                       int column,
                                       tkui_list_view_column_autosize mode,
                                       int *width)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    const tkui_list_model *model = &node->list->model;
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    tkui_text_font *font = NULL;
    uint64_t revision = model->revision;
    int first = 0, end = model->count;
    int row, measured,
        padding = tkui_sdl_app_px(
            window,
            node->state.style.override_mask & TKUI_STYLE_PADDING ? node->state.style.padding : 4);
    int extra = tkui_sdl_app_px(window, 14);
    int64_t wanted = 0;
    tkui_status status = tkui_sdl_app_font_open(node->state.app->font_cache,
                                                &node->state.app->state.effective_theme,
                                                &node->state.style,
                                                window->size.display_scale,
                                                node->state.app->state.high_contrast,
                                                path && *path ? path : NULL,
                                                0,
                                                &font);
    /* The renderer limits each physical indentation to its own raster limit. */
    if (padding > 32767)
    {
        padding = 32767;
    }
    if (node->state.list.source_active)
    {
        /* Same geometry as the screenshot: no scanning even with INT_MAX lines. */
        tkui_sdl_list_view_visible_rows(node->list->view, &first, &end);
    }
    for (row = mode == TKUI_LIST_VIEW_AUTOSIZE_CONTENT ? first : -1;
         status == TKUI_OK && row < (mode == TKUI_LIST_VIEW_AUTOSIZE_HEADER ? 0 : end);
         row = row < 0 ? first : row + 1)
    {
        char *owned = NULL;
        const char *text = NULL;
        if (row < 0)
        {
            text = model->columns[column].text;
        }
        else if (node->state.list.source_active)
        {
            /* The copy does not retain borrowed text after a user callback. */
            status = tkui_sdl_app_list_source_text(node, row, column, &owned);
            text = owned;
        }
        else
        {
            text = tkui_core_list_model_cell(model, row, column);
        }
        if (status == TKUI_OK)
        {
            status = list_text_width(font, text, &measured);
        }
        tkui_free(owned);
        if (status == TKUI_OK)
        {
            int64_t candidate = (int64_t)measured + 2 * padding + (row < 0 ? extra : 0);
            if (candidate > wanted)
            {
                wanted = candidate;
            }
        }
    }
    tkui_text_font_destroy(font);
    if (status == TKUI_OK && model->revision != revision)
    {
        status = TKUI_ERROR_VALIDATION;
    }
    if (status == TKUI_OK)
    {
        double dip = (double)wanted / window->size.display_scale;
        /* Rounding up prevents the reverse DPI conversion from cropping text. */
        int result = dip >= 16000 ? 16000 : (int)dip;
        if (result < 16000 && (double)result < dip)
        {
            ++result;
        }
        *width = result < 1 ? 1 : result;
    }
    return status;
}
