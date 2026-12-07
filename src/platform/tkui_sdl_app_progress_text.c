/** @file tkui_sdl_app_progress_text.c @brief Transactions source/caption public SDL ProgressBar. */
#include "tkui_sdl_app_progress_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_layout.h>
#include <SDL3/SDL.h>
#include <string.h>

/**
 * @brief Selects custom text or formats auto-percent/waiting.
 * @param node Live ProgressBar with source model; not NULL.
 * @param buffer Borrowing output of at least five bytes for auto-percentage; not NULL.
 * @return Borrowed UTF-8 source, a constant string or buffer; no need to release.
 */
static const char *progress_text(const tkui_widget *node, char *buffer)
{
    const char *text = tkui_label_model_text(node->progress->source);
    int percentage, length = 0;
    if (*text)
    {
        return text;
    }
    if (node->state.progress.mode == TKUI_PROGRESS_INDETERMINATE)
    {
        return "\xe2\x80\xa6";
    }
    percentage = tkui_core_progress_value_pixels(
        node->state.minimum, node->state.maximum, node->state.value, 100);
    if (percentage >= 100)
    {
        buffer[length++] = '1';
    }
    if (percentage >= 10)
    {
        buffer[length++] = (char)('0' + percentage / 10 % 10);
    }
    buffer[length++] = (char)('0' + percentage % 10);
    buffer[length++] = '%';
    buffer[length] = 0;
    return buffer;
}

/**
 * @brief Prepares one independent caption and a common physical geometry.
 * @param window Borrowed live window scale; not NULL.
 * @param node Borrowed placed ProgressBar; not NULL.
 * @param view Borrowed current or independent candidate caption; not NULL.
 * @param placement Atomic output of geometry is required.
 * @param font_height Required output of the full height of the selected row in physical pixels.
 * @return OK or error; view_prepare saves the previous ready cache on failure.
 */
static tkui_status progress_prepare_view(tkui_window *window,
                                         tkui_widget *node,
                                         tkui_caption_view *view,
                                         tkui_progress_placement *placement,
                                         int *font_height)
{
    tkui_progress_layout_input input = { 0 };
    tkui_progress_placement next;
    int width, height;
    tkui_status status = tkui_caption_view_measure(view, &width, &height);
    if (status != TKUI_OK)
    {
        return status;
    }
    input.bounds = node->state.layout_bounds;
    input.padding = tkui_sdl_app_px(window,
                                    node->state.style.override_mask & TKUI_STYLE_PADDING
                                        ? node->state.style.padding
                                        : node->state.layout.padding);
    input.font_height = height;
    input.track_thickness = tkui_sdl_app_px(window, 12);
    input.radius = tkui_sdl_app_px(window,
                                   node->state.style.override_mask & TKUI_STYLE_RADIUS
                                       ? node->state.style.radius
                                       : node->state.app->state.effective_theme.radius);
    input.minimum = node->state.minimum;
    input.maximum = node->state.maximum;
    input.value = node->state.value;
    input.show_text = node->state.progress.show_text;
    input.indeterminate = node->state.progress.mode == TKUI_PROGRESS_INDETERMINATE;
    input.phase = node->state.progress.phase;
    if (!tkui_core_progress_layout(&input, &next))
    {
        return TKUI_ERROR_FORMAT;
    }
    status = tkui_caption_view_prepare(view,
                                       &next.track,
                                       tkui_sdl_app_px(window, 4),
                                       0,
                                       (tkui_text_alignment)node->state.text_align);
    if (status == TKUI_OK)
    {
        *placement = next;
        *font_height = height;
    }
    return status;
}

/**
 * @brief Creates a text model and display caption before publishing a new line.
 * @param node A new ProgressBar with a valid general state; not NULL.
 * @param caption The text to be copied is UTF-8, not NULL. The empty string includes the percentage autoformat.
 * @param scale Positive content scale owner window.
 * @return OK or error; the general factory cleanup releases a partial node->progress.
 */
tkui_status tkui_sdl_app_progress_create(tkui_widget *node, const char *caption, float scale)
{
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    char text[5];
    int width;
    tkui_status status;
    node->progress = (tkui_sdl_app_progress *)tkui_alloc(sizeof(*node->progress));
    if (!node->progress)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = tkui_label_model_create(caption, &node->progress->source);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_app_button_create(node->state.app->font_cache,
                                            progress_text(node, text),
                                            &node->state.app->state.effective_theme,
                                            &node->state.style,
                                            scale,
                                            node->state.app->state.high_contrast,
                                            path && *path ? path : NULL,
                                            0,
                                            0,
                                            &node->progress->caption);
    }
    if (status == TKUI_OK)
    {
        status = tkui_caption_view_measure(
            node->progress->caption->view, &width, &node->progress->font_height);
    }
    return status;
}

/**
 * @brief Removes captions to custom models and terminates the resource without SDK callbacks.
 * @param progress Ownership to be transferred or NULL.
 * @return Returns nothing; all strings/caches/fonts become invalid.
 */
void tkui_sdl_app_progress_destroy(tkui_sdl_app_progress *progress)
{
    if (progress)
    {
        tkui_sdl_app_button_destroy(progress->caption);
        tkui_label_model_destroy(progress->source);
        tkui_free(progress);
    }
}

/**
 * @brief Measures the total natural width or full height of the caption without shrinking the font.
 * @param node Live ProgressBar; not NULL, resources are borrowed.
 * @param width Internal width or -1; not used for single-line height.
 * @param vertical Zero for width, one for height.
 * @param extent Required output of physical pixels without external padding.
 * @param context Unused. May be NULL.
 * @return OK or measurement error; current geometry remains unchanged.
 */
tkui_status tkui_sdl_app_progress_measure(
    const tkui_widget *node, int width, int vertical, int *extent, void *context)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_sdl_app_button *caption = node->progress->caption;
    int natural = tkui_sdl_app_px(window, vertical ? 10 : 160);
    int padding = tkui_sdl_app_px(window,
                                  node->state.style.override_mask & TKUI_STYLE_PADDING
                                      ? node->state.style.padding
                                      : node->state.layout.padding);
    (void)width;
    (void)context;
    if (vertical && node->state.progress.show_text)
    {
        int measured_width, height;
        tkui_status status =
            tkui_caption_view_measure(caption->pending_view ? caption->pending_view : caption->view,
                                      &measured_width,
                                      &height);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (height > natural)
        {
            natural = height;
        }
    }
    *extent = natural > 2 * padding ? natural - 2 * padding : 0;
    return TKUI_OK;
}

/**
 * @brief Prepares caption/font pending without changing the user source model.
 * @param node Live ProgressBar; not NULL, under lifetime/SDK guard.
 * @param theme Borrowed resolved topic; not NULL.
 * @param style Borrowing valid style; not NULL.
 * @param scale Positive final content scale.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @return OK or error; the committed pair is saved on failure.
 */
tkui_status tkui_sdl_app_progress_stage(tkui_widget *node,
                                        const tkui_theme *theme,
                                        const tkui_style *style,
                                        float scale,
                                        int high_contrast)
{
    return tkui_sdl_app_button_stage(node->progress->caption, theme, style, scale, high_contrast);
}

/**
 * @brief Prepares the selected current/pending pair and saves the corresponding geometry.
 * @param window Borrowed live window; not NULL.
 * @param node Borrowed placed ProgressBar; not NULL.
 * @return OK or error without publishing new geometry on failure.
 */
tkui_status tkui_sdl_app_progress_prepare(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_progress *progress = node->progress;
    tkui_sdl_app_button *caption = progress->caption;
    int pending = caption->pending_view != NULL;
    return progress_prepare_view(window,
                                 node,
                                 pending ? caption->pending_view : caption->view,
                                 pending ? &progress->pending_placement : &progress->placement,
                                 pending ? &progress->pending_font_height : &progress->font_height);
}

/**
 * @brief Publishes or deletes the ready font/caption pair of the strip.
 * @param node A live node with or without ProgressBar resources; not NULL.
 * @param commit A non-zero value confirms pending after successfully layouting the entire tree.
 * @return Returns nothing; the source and numeric properties are unchanged.
 */
void tkui_sdl_app_progress_finish(tkui_widget *node, int commit)
{
    tkui_sdl_app_progress *progress = node->progress;
    if (progress)
    {
        if (commit && progress->caption->pending_view)
        {
            progress->placement = progress->pending_placement;
            progress->font_height = progress->pending_font_height;
            tkui_sdl_app_button_commit(progress->caption);
        }
        else if (!commit)
        {
            tkui_sdl_app_button_discard(progress->caption);
        }
    }
}

/**
 * @brief Updates an independent display caption or transactionally changes the entire layout.
 * @param node Live ProgressBar with temporary candidate properties/source; not NULL, under SDK guard.
 * @param relayout A non-zero value requires a test layout of the entire mixed window.
 * @return OK or error; if failed, the caller restores its common properties/source.
 */
tkui_status tkui_sdl_app_progress_publish(tkui_widget *node, int relayout)
{
    tkui_sdl_app_progress *progress = node->progress;
    tkui_sdl_app_button *caption = progress->caption;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_label_model *model = NULL, *previous = caption->model;
    tkui_caption_view *view = NULL;
    tkui_progress_placement placement = progress->placement;
    char percentage[5];
    const char *text = progress_text(node, percentage);
    int width, height = progress->font_height;
    tkui_status status = TKUI_OK;
    if (strcmp(tkui_label_model_text(previous), text))
    {
        status = tkui_label_model_create(text, &model);
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_create(model, caption->font, &view);
        }
        if (status == TKUI_OK)
        {
            status = tkui_caption_view_measure(view, &width, &height);
        }
        relayout |= node->state.progress.show_text && height != progress->font_height;
    }
    if (status == TKUI_OK && relayout)
    {
        /* The independent view of the current font is removed before the font itself can be replaced. */
        tkui_caption_view_destroy(view);
        view = NULL;
        if (model)
        {
            caption->model = model;
        }
        if (window->state.update_depth)
        {
            status = tkui_sdl_app_progress_stage(node,
                                                 &node->state.app->state.effective_theme,
                                                 &node->state.style,
                                                 window->size.display_scale,
                                                 node->state.app->state.high_contrast);
            tkui_sdl_app_progress_finish(node, status == TKUI_OK);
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
            caption->model = previous;
        }
    }
    else if (status == TKUI_OK && view)
    {
        if (node->state.layout_placed)
        {
            status = progress_prepare_view(window, node, view, &placement, &height);
        }
        if (status == TKUI_OK)
        {
            tkui_caption_view_destroy(caption->view);
            caption->view = view;
            caption->model = model;
            progress->placement = placement;
            progress->font_height = height;
            view = NULL;
        }
    }
    if (status == TKUI_OK)
    {
        if (model)
        {
            tkui_label_model_destroy(previous);
            model = NULL;
        }
        tkui_sdl_app_progress_frame(node, tkui_sdl_ticks(), NULL, 0);
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    tkui_caption_view_destroy(view);
    tkui_label_model_destroy(model);
    return status;
}

/**
 * @brief Designates an independent user source model without a public CHANGE.
 * @param node Live verified ProgressBar UI thread; not NULL.
 * @param text Verified strict UTF-8 with zero up to 65536 bytes; not NULL.
 * @return OK or error; the previous source and display caption are retained on failure.
 */
tkui_status tkui_sdl_app_progress_set_text(tkui_widget *node, const char *text)
{
    tkui_sdl_app_progress *progress = node->progress;
    tkui_app *app = node->state.app;
    tkui_label_model *model = NULL, *previous = progress->source;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    if (!strcmp(tkui_label_model_text(previous), text))
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    status = tkui_label_model_create(text, &model);
    if (status != TKUI_OK)
    {
        return tkui_sdl_app_remember(app, status);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    progress->source = model;
    status = tkui_sdl_app_progress_publish(node, 0);
    if (status == TKUI_OK)
    {
        tkui_label_model_destroy(previous);
    }
    else
    {
        progress->source = previous;
        tkui_label_model_destroy(model);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
}
