/** @file tkui_sdl_app_text.c @brief Preparation and CPU composition of text nodes of SDL tree. */
#include "tkui_sdl_app_internal.h"
#include "tkui_sdl_code_editor.h"
#include "tkui_sdl_app_tab_internal.h"
#include "tkui_sdl_app_toolbar_internal.h"
#include "tkui_sdl_app_text_internal.h"
#include "tkui_sdl_app_sprite_internal.h"
#include "tkui_sdl_app_splitter_internal.h"
#include "tkui_sdl_app_scroll_internal.h"
#include "tkui_sdl_app_rating_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_menu_bar_internal.h"
#include "tkui_sdl_app_progress_internal.h"
#include "tkui_sdl_app_spinner_internal.h"
#include "tkui_sdl_app_chart_internal.h"
#include "tkui_sdl_app_slider_internal.h"
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_tree_internal.h"
#include "tkui_sdl_app_breadcrumb_internal.h"
#include "tkui_sdl_app_calendar_internal.h"
#include "tkui_sdl_app_picker_internal.h"
#include "../core/tkui_raster_internal.h"
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_raster_marks.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_button_visual.h>
#include <tactik/core/tkui_raster_image.h>
#include <tactik/core/tkui_number_visual.h>
#include "tkui_sdl_app_number_internal.h"

#ifdef TACTIK_TESTING
/** @brief The total number of nodes before the cut-off in the test copy of the composer. */
size_t tkui_test_draw_visits;
#endif

/**
 * @brief Reads the internal indentation of the node in the physical pixels of the window.
 * @param window Borrowed scale window; not NULL.
 * @param widget Borrowed host with verified settings; not NULL.
 * @return Non-negative indentation; explicit style takes precedence over layout.
 */
static int text_padding(const tkui_window *window, const tkui_widget *widget)
{
    return tkui_sdl_app_px(window,
                           widget->state.style.override_mask & TKUI_STYLE_PADDING
                               ? widget->state.style.padding
                               : widget->state.layout.padding);
}

/**
 * @brief Passes the sheet measurement to the Label set owner with the current alignment.
 * @param widget Borrowed live Label UI thread; not NULL.
 * @param width The internal physical width of the height-pass, -1 for natural width.
 * @param vertical Zero for width, one for height.
 * @param extent Required output size without padding.
 * @param context Borrowed tkui_sdl_app_label owned by widget; not NULL.
 * @return OK or text/memory error; current resources are not replaced.
 */
tkui_status tkui_sdl_app_text_measure(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context)
{
    return tkui_sdl_app_label_measure((tkui_sdl_app_label *)context,
                                      width,
                                      vertical,
                                      (tkui_text_alignment)widget->state.text_align,
                                      extent);
}

/**
 * @brief Measures the single-line editor/ComboBox with the previous minimum theme width and height, while retaining real metrics.
 * @param widget Borrowed live EditLine/NumberBox/ComboBox; not NULL.
 * @param width The internal width of the height-pass; the single-line height is not dependent on it.
 * @param vertical Zero for natural width, one for height.
 * @param extent Required pixel output without padding; saved on error.
 * @param context Borrowed tkui_sdl_app_edit owned by widget; not NULL.
 * @return OK or measurement error; text and highlighting remain unchanged.
 */
tkui_status tkui_sdl_app_edit_measure_leaf(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_text_metrics metrics;
    tkui_status status = tkui_sdl_app_edit_measure((tkui_sdl_app_edit *)context, &metrics);
    int minimum, natural;
    (void)width;
    if (status != TKUI_OK)
    {
        return status;
    }
    minimum = tkui_sdl_app_px(
        window, vertical ? widget->state.app->state.effective_theme.control_height : 160);
    natural = tkui_layout_extent_add(metrics.height, 2);
    if (!vertical)
    {
        natural = tkui_layout_extent_add(
            metrics.width, tkui_sdl_app_px(window, widget->state.kind == TKUI_COMBO_BOX ? 52 : 24));
    }
    *extent = natural > minimum ? natural : minimum;
    return TKUI_OK;
}

/**
 * @brief Converts the requested DIP images to a safe physical size for the CPU renderer.
 * @param window Borrowed live window with a final positive scale; not NULL.
 * @param node A borrowed button with its own image or empty resource; not NULL.
 * @param width Required output width 0..32767 px.
 * @param height Required output height 0..32767 px.
 * @return Returns nothing; 0/0 means no image.
 */
static void text_button_image_extent(const tkui_window *window,
                                     const tkui_widget *node,
                                     int *width,
                                     int *height)
{
    int physical_width =
        node->state.picture.pixels
            ? tkui_sdl_app_px(window,
                              node->state.button.image_width ? node->state.button.image_width
                                                             : node->state.picture.width)
            : 0;
    int physical_height =
        node->state.picture.pixels
            ? tkui_sdl_app_px(window,
                              node->state.button.image_height ? node->state.button.image_height
                                                              : node->state.picture.height)
            : 0;
    *width = physical_width < 32767 ? physical_width : 32767;
    *height = physical_height < 32767 ? physical_height : 32767;
}

/**
 * @brief Measures a single-line label, button, or selection without external padding.
 * @param widget Borrowed live Badge/Button/Checkbox/Radio UI thread; not NULL.
 * @param width The internal physical width of the height-pass, for a single line is ignored.
 * @param vertical Zero for width, one for height.
 * @param extent Required output size without padding; saved on error.
 * @param context Borrowed tkui_sdl_app_button; not NULL.
 * @return OK or text error; Badge has the exact measure of the caption, buttons - minimum 88 DIP.
 */
tkui_status tkui_sdl_app_button_measure_leaf(
    const tkui_widget *widget, int width, int vertical, int *extent, void *context)
{
    tkui_sdl_app_button *button = (tkui_sdl_app_button *)context;
    tkui_caption_view *view = button->pending_view ? button->pending_view : button->view;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    int measured_width, measured_height, natural, minimum;
    tkui_status status = tkui_caption_view_measure(view, &measured_width, &measured_height);
    (void)width;
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind == TKUI_BADGE)
    {
        /* Layout adds padding to the tag; the minimums of the normal button do not apply to it. */
        *extent = vertical ? measured_height : measured_width;
        return TKUI_OK;
    }
    if (tkui_sdl_app_choice_kind(widget->state.kind))
    {
        int indicator = tkui_sdl_app_px(window, widget->state.kind == TKUI_CHECKBOX ? 16 : 18);
        natural = vertical ? (measured_height > indicator ? measured_height : indicator)
                           : tkui_layout_extent_add(
                                 measured_width,
                                 tkui_layout_extent_add(indicator, tkui_sdl_app_px(window, 8)));
        if (!text_padding(window, widget) &&
            !(widget->state.style.override_mask & TKUI_STYLE_PADDING))
        {
            natural = tkui_layout_extent_add(natural, tkui_sdl_app_px(window, 8));
        }
        minimum =
            vertical
                ? tkui_sdl_app_px(window, widget->state.app->state.effective_theme.control_height)
                : 0;
        *extent = natural > minimum ? natural : minimum;
        return TKUI_OK;
    }
    if (widget->state.picture.pixels)
    {
        int image_width, image_height;
        int has_text = *tkui_label_model_text(button->model) != 0;
        int gap = has_text ? tkui_sdl_app_px(window, widget->state.button.image_gap) : 0;
        int stacked = widget->state.button.image_placement == TKUI_BUTTON_IMAGE_TOP ||
                      widget->state.button.image_placement == TKUI_BUTTON_IMAGE_BOTTOM;
        int content_height;
        text_button_image_extent(window, widget, &image_width, &image_height);
        content_height = image_height;
        if (stacked)
        {
            if (has_text)
            {
                content_height = tkui_layout_extent_add(
                    content_height, tkui_layout_extent_add(measured_height, gap));
            }
            measured_width = measured_width > image_width ? measured_width : image_width;
        }
        else
        {
            content_height =
                has_text && measured_height > content_height ? measured_height : content_height;
            measured_width =
                tkui_layout_extent_add(measured_width, tkui_layout_extent_add(image_width, gap));
        }
        if (!text_padding(window, widget))
        {
            /* As in the previous backend: explicit padding adds layout, the normal button needs a reserve. */
            content_height = tkui_layout_extent_add(content_height, tkui_sdl_app_px(window, 12));
        }
        measured_height = measured_height > content_height ? measured_height : content_height;
    }
    natural = vertical ? measured_height
                       : tkui_layout_extent_add(measured_width, tkui_sdl_app_px(window, 32));
    if (!vertical && tkui_sdl_app_button_menu_kind(widget->state.kind))
    {
        /* The arrow reserves a separate width over the normal caption side indents. */
        natural = tkui_layout_extent_add(natural, tkui_sdl_app_px(window, 32));
    }
    minimum = tkui_sdl_app_px(
        window, vertical ? widget->state.app->state.effective_theme.control_height : 88);
    *extent = natural > minimum ? natural : minimum;
    return TKUI_OK;
}

/**
 * @brief Prepares the current/pending caption of a Badge, button, selection, or ToggleSwitch.
 * @param window Borrowed scale window; not NULL.
 * @param node Borrowed Badge/Button/Checkbox/Radio/ToggleSwitch with ready bounds; not NULL.
 * @return OK or caption error; explicit style padding, including zero, takes precedence.
 */
static tkui_status text_prepare_button(tkui_window *window, tkui_widget *node)
{
    tkui_sdl_app_button *button = node->button;
    tkui_button_parts parts;
    int padding = text_padding(window, node);
    if (node->state.kind == TKUI_RATING_CONTROL)
    {
        return tkui_sdl_app_rating_prepare(window, node);
    }
    if (node->state.kind == TKUI_BADGE)
    {
        return tkui_caption_view_prepare(button->pending_view ? button->pending_view : button->view,
                                         &node->state.layout_bounds,
                                         padding,
                                         padding,
                                         (tkui_text_alignment)node->state.text_align);
    }
    if (node->state.kind == TKUI_TOGGLE_SWITCH)
    {
        return tkui_sdl_app_toggle_prepare(window, node);
    }
    if (tkui_sdl_app_choice_kind(node->state.kind))
    {
        tkui_caption_view *view = button->pending_view ? button->pending_view : button->view;
        tkui_choice_placement placement;
        int width, height;
        tkui_status status = tkui_caption_view_measure(view, &width, &height);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (!padding && !(node->state.style.override_mask & TKUI_STYLE_PADDING))
        {
            padding = tkui_sdl_app_px(window, 4);
        }
        if (!tkui_core_choice_layout(
                &node->state.layout_bounds,
                padding,
                tkui_sdl_app_px(window, node->state.kind == TKUI_CHECKBOX ? 16 : 18),
                height,
                tkui_sdl_app_px(window, 8),
                &placement))
        {
            return TKUI_ERROR_FORMAT;
        }
        status = tkui_caption_view_prepare(
            view, &placement.text, 0, 0, (tkui_text_alignment)node->state.text_align);
        if (status == TKUI_OK)
        {
            if (button->pending_view)
            {
                button->pending_choice_layout = placement;
            }
            else
            {
                button->choice_layout = placement;
            }
        }
        return status;
    }
    if (!tkui_core_button_parts_layout(
            &node->state.layout_bounds,
            tkui_sdl_app_button_menu_kind(node->state.kind) ? tkui_sdl_app_px(window, 32) : 0,
            &parts))
    {
        return TKUI_ERROR_FORMAT;
    }
    if (!padding && !(node->state.style.override_mask & TKUI_STYLE_PADDING))
    {
        padding = tkui_sdl_app_px(window, 8);
    }
    if (node->state.picture.pixels)
    {
        tkui_button_content_input input = { 0 };
        tkui_button_content_placement placement;
        tkui_caption_view *view = button->pending_view ? button->pending_view : button->view;
        tkui_status status = tkui_caption_view_measure(view, &input.text_width, &input.text_height);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (!*tkui_label_model_text(button->model))
        {
            input.text_width = 0;
            input.text_height = 0;
        }
        input.bounds = parts.primary;
        input.padding = padding;
        text_button_image_extent(window, node, &input.image_width, &input.image_height);
        input.gap = tkui_sdl_app_px(window, node->state.button.image_gap);
        input.placement = node->state.button.image_placement;
        input.alignment = node->state.text_align;
        if (!tkui_core_button_content_layout(&input, &placement))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        status = tkui_caption_view_prepare(
            view, &placement.text, 0, 0, (tkui_text_alignment)node->state.text_align);
        if (status == TKUI_OK)
        {
            if (button->pending_view)
            {
                button->pending_image_layout = placement;
            }
            else
            {
                button->image_layout = placement;
            }
        }
        return status;
    }
    return tkui_caption_view_prepare(button->pending_view ? button->pending_view : button->view,
                                     &parts.primary,
                                     padding,
                                     padding,
                                     (tkui_text_alignment)node->state.text_align);
}

/**
 * @brief Prepares the editor by reserving the ComboBox arrow, the NumberBox spin buttons and the horizontal margin.
 * @param window Borrowed live window scale; not NULL.
 * @param node Borrowed EditLine/NumberBox/ComboBox with resources; not NULL, bounds are already placed.
 * @return OK or controller error; explicit style padding, including zero, takes precedence.
 */
static tkui_status text_prepare_edit(tkui_window *window, tkui_widget *node)
{
    int padding = text_padding(window, node);
    int horizontal = padding;
    tkui_core_rect bounds = node->state.layout_bounds;
    if (node->state.kind == TKUI_NUMBER_BOX &&
        node->state.number.spin_placement != TKUI_NUMBER_SPIN_HIDDEN)
    {
        tkui_core_rect down, up;
        tkui_sdl_app_number_parts(node, &down, &up);
        int edge =
            node->state.number.spin_placement == TKUI_NUMBER_SPIN_INLINE ? down.left : up.left;
        bounds.right = edge >= bounds.left && edge <= bounds.right ? edge : bounds.left;
    }
    if (node->state.kind == TKUI_COMBO_BOX)
    {
        int reserved = tkui_sdl_app_px(window, 28);
        bounds.right =
            bounds.right - bounds.left > reserved ? bounds.right - reserved : bounds.left;
    }
    if (!padding && !(node->state.style.override_mask & TKUI_STYLE_PADDING))
    {
        horizontal = tkui_sdl_app_px(window, 8);
    }
    return tkui_sdl_app_edit_prepare(node->edit,
                                     &bounds,
                                     horizontal,
                                     padding,
                                     (tkui_text_alignment)node->state.text_align,
                                     tkui_sdl_app_px(window, 1) > 0 ? tkui_sdl_app_px(window, 1)
                                                                    : 1);
}

/**
 * @brief Prepares the caption on the final borders with style and alignment.
 * @param window Borrowed window with current zoom, not NULL.
 * @param node Borrowed placed Label with live resources, not NULL.
 * @return OK or text preparation error. The test snapshot changes during the transaction.
 */
tkui_status tkui_sdl_app_text_prepare_label(tkui_window *window, tkui_widget *node)
{
    tkui_label_view *view =
        node->label->pending_view ? node->label->pending_view : node->label->view;
    int padding = text_padding(window, node);
    return tkui_label_view_prepare(view,
                                   &node->state.layout_bounds,
                                   padding,
                                   padding,
                                   (tkui_text_alignment)node->state.text_align,
                                   TKUI_LABEL_WRAP_UNICODE);
}

/**
 * @brief Hosts the subtree and prepares visible captions, including TabView headers.
 * @param root Borrowing window or node within already selected borders, not NULL.
 * @return OK or first error; external pending waits for commit/discard, local TabViews exit.
 */
tkui_status tkui_sdl_app_text_layout(tkui_widget *root)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, root);
    tkui_widget *node;
    tkui_status status = TKUI_OK;
    /* Page visibility and new headers can change the full height of the bar before arrange. */
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        if (node->tab && !node->tab->staged)
        {
            status = tkui_sdl_app_tab_stage(node,
                                            &window->state.app->state.effective_theme,
                                            window->size.display_scale,
                                            window->state.app->state.high_contrast);
            if (status != TKUI_OK)
            {
                goto finished;
            }
            node->tab->layout_staged = 1;
        }
    }
    status =
        root == window ? tkui_sdl_app_layout(window) : tkui_sdl_app_layout_branch(window, root);
    if (status != TKUI_OK)
    {
        goto finished;
    }
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        if (node->label && node->state.layout_placed)
        {
            status = tkui_sdl_app_text_prepare_label(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->edit && node->state.layout_placed)
        {
            status = text_prepare_edit(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->button && node->state.layout_placed)
        {
            status = text_prepare_button(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->menu_bar && node->state.layout_placed)
        {
            status = tkui_sdl_menu_bar_view_arrange(node->pending_menu_bar ? node->pending_menu_bar
                                                                           : node->menu_bar,
                                                    &node->state.layout_bounds,
                                                    (tkui_text_alignment)node->state.text_align);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->slider && node->state.layout_placed)
        {
            status = tkui_sdl_app_slider_prepare(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->tab && node->state.layout_placed)
        {
            status = tkui_sdl_app_tab_prepare(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->picker && node->state.layout_placed)
        {
            status = tkui_sdl_app_picker_prepare(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->calendar && node->state.layout_placed)
        {
            status = tkui_sdl_app_calendar_prepare(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->breadcrumb && node->state.layout_placed)
        {
            status = tkui_sdl_app_breadcrumb_prepare(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->tree && node->state.layout_placed)
        {
            status = tkui_sdl_app_tree_prepare(window, node);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_tree_edit_place(node);
            }
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->list && node->state.layout_placed)
        {
            status = tkui_sdl_app_list_prepare(window, node);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_list_edit_place(node);
            }
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
        if (node->progress && node->state.layout_placed)
        {
            status = tkui_sdl_app_progress_prepare(window, node);
            if (status != TKUI_OK)
            {
                goto finished;
            }
        }
    }
finished:
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        if (node->tab && node->tab->layout_staged)
        {
            tkui_sdl_app_tab_finish(node, status == TKUI_OK);
        }
    }
    return status;
}

/**
 * @brief Prepares separate font/view text components without replacing current resources.
 * @param root The borrowed subtree root in the window with the confirmed scale is not NULL.
 * @param theme Borrowed new valid topic; not NULL.
 * @param high_contrast A non-zero value disables custom glyph colors.
 * @return OK or first error; partial pending must be discarded by the caller.
 */
tkui_status tkui_sdl_app_text_stage(tkui_widget *root, const tkui_theme *theme, int high_contrast)
{
    return tkui_sdl_app_text_stage_resources(root, theme, high_contrast, 1);
}

/**
 * @brief Prepares the tree resources according to the reason for the layout change.
 * @param root Borrowed live root of subtree, not NULL.
 * @param theme Borrowed valid topic, not NULL.
 * @param high_contrast A non-zero value disables colored glyphs.
 * @param stage_labels A non-zero value prepares a new font/view pair for Label.
 * @return OK or the first error requiring the reset of prepared resources.
 */
tkui_status tkui_sdl_app_text_stage_resources(tkui_widget *root,
                                              const tkui_theme *theme,
                                              int high_contrast,
                                              int stage_labels)
{
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, root);
    tkui_widget *node;
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        if (node->chart)
        {
            tkui_status status =
                tkui_sdl_app_chart_stage(node, theme, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->code)
        {
            tkui_status status =
                tkui_sdl_code_stage(node, theme, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->label && stage_labels)
        {
            tkui_status status = tkui_sdl_app_label_stage(
                node->label, theme, &node->state.style, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->edit)
        {
            tkui_status status = tkui_sdl_app_edit_stage(
                node->edit, theme, &node->state.style, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->button)
        {
            tkui_status status = tkui_sdl_app_button_stage(
                node->button, theme, &node->state.style, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->menu_bar)
        {
            tkui_status status = tkui_sdl_app_menu_bar_stage(
                node, theme, &node->state.style, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->slider)
        {
            tkui_status status = tkui_sdl_app_slider_stage(
                node, theme, &node->state.style, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->progress)
        {
            tkui_status status = tkui_sdl_app_progress_stage(
                node, theme, &node->state.style, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->tab)
        {
            tkui_status status =
                tkui_sdl_app_tab_stage(node, theme, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->picker)
        {
            tkui_status status =
                tkui_sdl_app_picker_stage(node, theme, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->calendar)
        {
            tkui_status status =
                tkui_sdl_app_calendar_stage(node, theme, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->breadcrumb)
        {
            tkui_status status = tkui_sdl_app_breadcrumb_stage(
                node, theme, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->tree)
        {
            tkui_status status =
                tkui_sdl_app_tree_stage(node, theme, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->list)
        {
            tkui_status status =
                tkui_sdl_app_list_stage(node, theme, window->size.display_scale, high_contrast);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
    }
    return TKUI_OK;
}

/**
 * @brief Completes a transaction of text component resources without user events.
 * @param root The borrowed root of the prepared UI thread subtree, not NULL.
 * @param commit Zero discards pending, non-zero publishes them.
 * @return Returns nothing; no pending is allowed.
 */
void tkui_sdl_app_text_finish(tkui_widget *root, int commit)
{
    tkui_widget *node;
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
        tkui_sdl_code_finish(node->code, commit);
        tkui_sdl_app_chart_finish(node, commit);
        tkui_sdl_app_menu_bar_finish(node, commit);
        tkui_sdl_app_progress_finish(node, commit);
        tkui_sdl_app_slider_finish(node, commit);
        tkui_sdl_app_list_finish(node, commit);
        tkui_sdl_app_tree_finish(node, commit);
        tkui_sdl_app_breadcrumb_finish(node, commit);
        tkui_sdl_app_calendar_finish(node, commit);
        tkui_sdl_app_picker_finish(node, commit);
        tkui_sdl_app_tab_finish(node, commit);
        if (node->label)
        {
            if (commit)
            {
                tkui_sdl_app_label_commit(node->label);
            }
            else
            {
                tkui_sdl_app_label_discard(node->label);
            }
        }
        if (node->edit)
        {
            if (commit)
            {
                tkui_sdl_app_edit_commit(node->edit);
            }
            else
            {
                tkui_sdl_app_edit_discard(node->edit);
            }
        }
        if (node->button)
        {
            if (commit)
            {
                tkui_sdl_app_button_commit(node->button);
            }
            else
            {
                tkui_sdl_app_button_discard(node->button);
            }
        }
    }
}

/**
 * @brief Continues a direct bypass of the window with the option to skip a whole branch.
 * @param node The current held tree node, not NULL.
 * @param root The upper limit of the bypass, not NULL.
 * @param descend A non-zero value allows children to visit.
 * @return Next node in the drawing order or NULL at the end of the bypass.
 */
static tkui_widget *text_next(tkui_widget *node, tkui_widget *root, int descend)
{
    if (descend && node->state.first_child)
    {
        return node->state.first_child;
    }
    while (node && node != root)
    {
        if (node->state.next)
        {
            return node->state.next;
        }
        node = node->state.parent;
    }
    return NULL;
}

/**
 * @brief Prepares the modified caption selection, text sessions and cart to the new frame.
 * @param window Borrowed live window of UI thread under SDK guard; not NULL.
 * @param now Monotone ms SDL; the cart clock uses the younger 32 bits.
 * @param deadline Required minimum absolute time in/out or UINT64_MAX.
 * @return OK or controller/SDK error; hidden/disabled fields do not add alarms.
 */
tkui_status tkui_sdl_app_text_update(tkui_window *window, uint64_t now, uint64_t *deadline)
{
    tkui_widget *node;
    for (node = window; node; node = text_next(node, window, node->text_update_branch))
    {
        if (node->label && node->state.layout_placed && !tkui_label_view_ready(node->label->view))
        {
            /* Type and program selection change the boundaries of the selection without re-layout the window. */
            tkui_status status = tkui_sdl_app_text_prepare_label(window, node);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->code)
        {
            tkui_status status = tkui_sdl_code_update(node, window, now, deadline);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->list)
        {
            tkui_status status = tkui_sdl_app_list_text_update(node, window);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->tree)
        {
            tkui_status status = tkui_sdl_app_tree_text_update(node, window);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (node->edit)
        {
            int visible = node->state.layout_placed &&
                          tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
            int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
            int focused =
                visible && enabled && window->input.keyboard_active &&
                window->input.focused == node->state.id &&
                !(node->state.parent && node->state.parent->tree &&
                  node->state.parent->state.tree_view.edit_updating) &&
                !(node->state.kind == TKUI_COMBO_BOX && window->state.app->combo_active == node);
            uint32_t delay;
            int caret;
            if (node->state.kind == TKUI_COMBO_BOX && !node->state.combo.editable)
            {
                tkui_status status = tkui_sdl_edit_control_search_focus(
                    node->edit->control,
                    focused && node->state.combo.text_search_enabled &&
                        window->state.app->combo_active != node);
                if (status != TKUI_OK)
                {
                    return status;
                }
                /* The search gets TEXT, but does not draw a cart or change the editor. */
                node->edit->focused = focused;
                node->edit->caret_visible = 0;
                continue;
            }
            if (focused != node->edit->focused)
            {
                tkui_status status = tkui_sdl_edit_control_focus(node->edit->control, focused);
                if (status != TKUI_OK)
                {
                    return status;
                }
                node->edit->focused = focused;
                status = tkui_sdl_edit_control_prepare_current(node->edit->control);
                if (status != TKUI_OK)
                {
                    return status;
                }
            }
            caret = tkui_sdl_edit_control_caret(
                node->edit->control,
                (uint32_t)now,
                tkui_system_caret_interval(&window->state.app->preferences),
                enabled,
                visible,
                &delay);
            if (caret != node->edit->caret_visible)
            {
                node->edit->caret_visible = caret;
                tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
            }
            if (delay && now <= UINT64_MAX - delay && now + delay < *deadline)
            {
                *deadline = now + delay;
            }
        }
    }
    return TKUI_OK;
}

/**
 * @brief Intersects the dirty clip with the component and all its ancestors in the canvas coordinates.
 * @param surface The local copy of the framebuffer that can be changed; not NULL.
 * @param node Borrowed live node; not NULL, tree acyclic.
 * @return 1 for non-empty intersection, otherwise 0; pixels and the base surface are not changed.
 */
static int text_clip(tkui_raster_surface *surface, const tkui_widget *node)
{
    const tkui_widget *source = node;
    for (; node; node = node->state.parent)
    {
        const tkui_core_rect *bounds = node != source && node->state.kind == TKUI_SCROLL_VIEW
                                           ? &node->scroll.page
                                           : &node->state.layout_bounds;
        surface->clip.left = tkui_raster_internal_max(surface->clip.left, bounds->left);
        surface->clip.top = tkui_raster_internal_max(surface->clip.top, bounds->top);
        surface->clip.right = tkui_raster_internal_min(surface->clip.right, bounds->right);
        surface->clip.bottom = tkui_raster_internal_min(surface->clip.bottom, bounds->bottom);
        if (surface->clip.right <= surface->clip.left || surface->clip.bottom <= surface->clip.top)
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Allows actual background surface with HC priority over style colors.
 * @param node Borrowed node or NULL for the application background.
 * @param app Borrowed application with published effective theme; not NULL.
 * @return The RGB color of the nearest visible background, Toolbar/TabView surface or theme background.
 */
static tkui_color text_background(const tkui_widget *node, const tkui_app *app)
{
    if (!app->state.high_contrast)
    {
        for (; node; node = node->state.parent)
        {
            if (node->state.style.override_mask & TKUI_STYLE_BACKGROUND)
            {
                return node->state.style.background;
            }
            if (node->state.kind == TKUI_TOOL_BAR)
            {
                return app->state.effective_theme.surface;
            }
            if (node->state.kind == TKUI_TAB_VIEW || node->state.kind == TKUI_TAB_VIEW_ITEM)
            {
                /* The page is already filled with a stripe snapshot; its children should use the same surface. */
                if (node->state.kind == TKUI_TAB_VIEW_ITEM && node->state.parent &&
                    (node->state.parent->state.style.override_mask & TKUI_STYLE_BACKGROUND))
                {
                    return node->state.parent->state.style.background;
                }
                return app->state.effective_theme.surface;
            }
        }
    }
    return app->state.effective_theme.background;
}

/**
 * @brief Reserves an internal shadow gutter for a decorative surface.
 * @param bounds Full component rectangle in physical pixels, passed by value.
 * @param margin Maximum gutter in physical pixels.
 * @return The frame within the component, or the original rectangle for compact sizes.
 */
static tkui_core_rect text_shadow_frame(tkui_core_rect bounds, int margin)
{
    if ((int64_t)bounds.right - bounds.left > 8 * margin &&
        (int64_t)bounds.bottom - bounds.top > 8 * margin)
    {
        bounds.left += margin;
        bounds.right -= margin;
        bounds.top += margin;
        bounds.bottom -= margin;
    }
    return bounds;
}

/**
 * @brief Draws a decorative badge with a sprite or a themed surface and a prepared caption.
 * @param surface Borrowing framebuffer from component/ancestor/dirty clip, not NULL.
 * @param window Borrowed live window under SDK guard, not NULL.
 * @param node A Badge placed with a committed caption, not NULL; does not give any resources.
 * @return SDL_OK or PLATFORM when the drawing invariant is broken; no input and no events.
 */
static tkui_sdl_status text_draw_badge(tkui_raster_surface *surface,
                                       tkui_window *window,
                                       tkui_widget *node)
{
    const tkui_app *app = window->state.app;
    const tkui_theme *theme = &app->state.effective_theme;
    unsigned mask = app->state.high_contrast ? 0 : node->state.style.override_mask;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    int accent = enabled && !app->state.high_contrast &&
                 theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC &&
                 !(mask & TKUI_STYLE_BACKGROUND);
    tkui_color fill = !enabled                       ? theme->disabled
                      : mask & TKUI_STYLE_BACKGROUND ? node->state.style.background
                      : accent                       ? theme->accent
                                                     : theme->surface_raised;
    tkui_color text = !enabled                 ? theme->muted
                      : mask & TKUI_STYLE_TEXT ? node->state.style.text
                      : accent                 ? theme->accent_text
                                               : theme->text;
    tkui_color border = mask & TKUI_STYLE_BORDER ? node->state.style.border
                        : accent                 ? theme->accent
                                                 : theme->border;
    int radius = tkui_sdl_app_px(
        window, mask & TKUI_STYLE_RADIUS ? node->state.style.radius : theme->radius);
    if ((!tkui_sdl_app_sprite_draw(surface,
                                   window,
                                   node,
                                   &node->state.layout_bounds,
                                   TKUI_SPRITE_BODY,
                                   enabled ? TKUI_SPRITE_NORMAL : TKUI_SPRITE_DISABLED,
                                   0,
                                   0) &&
         !tkui_raster_theme_box(surface,
                                &node->state.layout_bounds,
                                fill,
                                border,
                                radius,
                                app->state.high_contrast ? NULL : theme,
                                tkui_sdl_app_px(window, 3),
                                enabled ? TKUI_RELIEF_RAISED : TKUI_RELIEF_FLAT)) ||
        tkui_caption_view_draw(node->button->view, surface, text) != TKUI_OK)
    {
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Draws focus just inside the control border so the border and its style stay visible.
 * @param surface Borrowed framebuffer clipped to the control and dirty region; not NULL.
 * @param window Borrowed window with the effective palette and valid DPI; not NULL.
 * @param bounds Full control bounds in physical pixels; not NULL.
 * @param radius Control corner radius in physical pixels.
 * @param background Resolved RGB fill beneath the indicator.
 * @return 1 for success or a control too small to inset; 0 for raster errors.
 */
static int text_draw_focus(tkui_raster_surface *surface,
                           const tkui_window *window,
                           const tkui_core_rect *bounds,
                           int radius,
                           tkui_color background)
{
    const tkui_app_state *app = &window->state.app->state;
    int inset = tkui_raster_internal_max(1, tkui_sdl_app_px(window, 1));
    if ((int64_t)bounds->right - bounds->left <= 2 * inset ||
        (int64_t)bounds->bottom - bounds->top <= 2 * inset)
    {
        return 1;
    }

    tkui_core_rect focus = {
        bounds->left + inset, bounds->top + inset, bounds->right - inset, bounds->bottom - inset
    };
    return tkui_raster_focus(surface,
                             &focus,
                             tkui_raster_internal_max(0, radius - inset),
                             window->size.display_scale,
                             &app->effective_theme,
                             background,
                             app->high_contrast);
}

/**
 * @brief Draws a button or choice with its surface, contrast-aware focus and caption.
 * @param surface Borrowed framebuffer from component/ancestor/dirty clip; not NULL.
 * @param window Borrowed live window under SDK guard; not NULL.
 * @param node A placed Button/Checkbox/Radio/ToggleSwitch with committed resources; not NULL.
 * @param now The monotonous milliseconds of a frame at 2^32 for common transition channels.
 * @return SDL_OK or PLATFORM when the invariant of the finished drawing is violated; no events.
 */
static tkui_sdl_status text_draw_button(tkui_raster_surface *surface,
                                        tkui_window *window,
                                        tkui_widget *node,
                                        uint32_t now)
{
    tkui_app *app = window->state.app;
    const tkui_theme *theme = &app->state.effective_theme;
    tkui_button_appearance appearance;
    tkui_button_parts parts;
    tkui_core_rect body = node->state.layout_bounds;
    tkui_color fill, border, text;
    unsigned sprite_state;
    if (node->state.kind == TKUI_TOGGLE_SWITCH)
    {
        return tkui_sdl_app_toggle_draw(
            surface, window, node, text_background(node->state.parent, app), now);
    }
    int menu = tkui_sdl_app_button_menu_kind(node->state.kind);
    int split = menu && node->state.kind != TKUI_DROP_DOWN_BUTTON;
    int hover = tkui_motion_sample(&node->state.hover_motion, now);
    int press = tkui_motion_sample(&node->state.press_motion, now);
    int depth = tkui_sdl_app_px(window, 5);
    int relief;
    int radius = tkui_sdl_app_px(window,
                                 !app->state.high_contrast &&
                                         (node->state.style.override_mask & TKUI_STYLE_RADIUS)
                                     ? node->state.style.radius
                                     : theme->radius);
    appearance.theme = theme;
    appearance.style = &node->state.style;
    appearance.background = text_background(node, app);
    appearance.parent_background = text_background(node->state.parent, app);
    appearance.variant = node->state.button.variant;
    appearance.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    appearance.selected =
        (node->state.kind == TKUI_TOGGLE_BUTTON || node->state.kind == TKUI_TOGGLE_SPLIT_BUTTON) &&
        node->state.checked != TKUI_UNCHECKED;
    appearance.high_contrast = app->state.high_contrast;
    appearance.invalid = node->state.validation.invalid;
    const tkui_theme *lighting = appearance.high_contrast ? NULL : theme;
    sprite_state = appearance.enabled ? TKUI_SPRITE_NORMAL : TKUI_SPRITE_DISABLED;
    if (appearance.selected)
    {
        sprite_state |= TKUI_SPRITE_CHECKED;
    }
    if (tkui_sdl_app_choice_kind(node->state.kind))
    {
        tkui_choice_appearance choice;
        tkui_choice_colors colors;
        tkui_core_rect box = node->button->choice_layout.indicator;
        int size = box.right - box.left;
        choice.theme = theme;
        choice.style = appearance.style;
        choice.background = appearance.background;
        choice.enabled = appearance.enabled;
        choice.checked = node->state.checked;
        choice.high_contrast = appearance.high_contrast;
        choice.invalid = appearance.invalid;
        /* The visible background covers the entire line on which the contrast of the caption and the indicator is calculated. */
        if (!choice.high_contrast && (node->state.style.override_mask & TKUI_STYLE_BACKGROUND) &&
            !tkui_raster_box(
                surface, &node->state.layout_bounds, choice.background, choice.background, 0))
        {
            return TKUI_SDL_PLATFORM;
        }
        colors = tkui_core_choice_colors(&choice, hover, press);
        if (choice.checked == TKUI_CHECKED)
        {
            sprite_state |= TKUI_SPRITE_CHECKED;
        }
        else if (choice.checked == TKUI_INDETERMINATE)
        {
            sprite_state |= TKUI_SPRITE_INDETERMINATE;
        }
        if (size > 0 &&
            !tkui_sdl_app_sprite_draw(
                surface, window, node, &box, TKUI_SPRITE_INDICATOR, sprite_state, hover, press))
        {
            int choice_relief = !choice.enabled  ? TKUI_RELIEF_FLAT
                                : choice.checked ? TKUI_RELIEF_RAISED - 2 * press
                                                 : TKUI_RELIEF_INSET;
            if (node->state.kind == TKUI_RADIO_BUTTON)
            {
                int drawn = lighting && lighting->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC
                                ? tkui_raster_theme_box(surface,
                                                        &box,
                                                        colors.fill,
                                                        colors.border,
                                                        size / 2,
                                                        lighting,
                                                        depth,
                                                        choice_relief)
                                : tkui_raster_circle(surface, &box, colors.fill, colors.border);
                if (!drawn)
                {
                    return TKUI_SDL_PLATFORM;
                }
                if (node->state.checked && size >= 4)
                {
                    int inset = (size + 3) / 4;
                    box.left += inset;
                    box.top += inset;
                    box.right -= inset;
                    box.bottom -= inset;
                    if (!tkui_raster_circle(surface, &box, colors.mark, colors.mark))
                    {
                        return TKUI_SDL_PLATFORM;
                    }
                }
            }
            else
            {
                int indicator_radius = radius;
                int thickness = tkui_raster_internal_max(1, tkui_sdl_app_px(window, 2));
                if (!(node->state.style.override_mask & TKUI_STYLE_RADIUS))
                {
                    indicator_radius = tkui_raster_internal_min(radius, tkui_sdl_app_px(window, 4));
                }
                if (!tkui_raster_theme_box(surface,
                                           &box,
                                           colors.fill,
                                           colors.border,
                                           indicator_radius,
                                           lighting,
                                           depth,
                                           choice_relief) ||
                    (node->state.checked == TKUI_CHECKED &&
                     !tkui_raster_tick(surface, &box, thickness, colors.mark)) ||
                    (node->state.checked == TKUI_INDETERMINATE &&
                     !tkui_raster_indeterminate(surface, &box, thickness, colors.mark)))
                {
                    return TKUI_SDL_PLATFORM;
                }
            }
        }
        fill = choice.background;
        text = colors.text;
        goto draw_focus;
    }
    fill = tkui_core_button_fill(&appearance, hover, press);
    border = tkui_core_button_border(&appearance, fill);
    relief = appearance.enabled && appearance.variant != TKUI_BUTTON_SUBTLE
                 ? TKUI_RELIEF_RAISED - 2 * press
                 : TKUI_RELIEF_FLAT;
    if (lighting && lighting->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC &&
        appearance.enabled && appearance.variant != TKUI_BUTTON_SUBTLE && !menu &&
        !app->sprite_atlas && !node->state.picture.pixels &&
        !(node->state.style.override_mask & TKUI_STYLE_FONT))
    {
        /* Reserve room only where the caption's existing horizontal padding permits it. */
        int margin =
            tkui_raster_internal_min(tkui_sdl_app_px(window, 3), text_padding(window, node));
        body = text_shadow_frame(body, margin);
    }
    if (node->state.kind == TKUI_HYPERLINK_BUTTON)
    {
        fill = appearance.background;
        border = tkui_core_hyperlink_border(&appearance);
    }
    if (!tkui_core_button_parts_layout(
            &node->state.layout_bounds, menu ? tkui_sdl_app_px(window, 32) : 0, &parts))
    {
        return TKUI_SDL_PLATFORM;
    }
    {
        tkui_raster_surface primary = *surface;
        int sprite_drawn;
        if (split)
        {
            primary.clip.right = tkui_raster_internal_min(primary.clip.right, parts.primary.right);
        }
        /* Resolve the fill even when only the menu side of a split button is dirty. */
        sprite_drawn = tkui_sdl_app_sprite_draw_button(&primary,
                                                       window,
                                                       node,
                                                       &node->state.layout_bounds,
                                                       sprite_state,
                                                       hover,
                                                       press,
                                                       appearance.parent_background,
                                                       &fill);
        if (!sprite_drawn && primary.clip.right > primary.clip.left &&
            !tkui_raster_theme_box_gradient(&primary,
                                            &body,
                                            node->state.kind == TKUI_HYPERLINK_BUTTON
                                                ? fill
                                                : tkui_core_button_top(&appearance, fill, press),
                                            fill,
                                            border,
                                            radius,
                                            lighting,
                                            depth,
                                            relief,
                                            body.left - node->state.layout_bounds.left))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    if (node->state.kind == TKUI_HYPERLINK_BUTTON)
    {
        appearance.background = fill;
        text = tkui_core_hyperlink_text(&appearance, hover, press);
    }
    else
    {
        text = tkui_core_button_text(&appearance, fill);
    }
    if (menu)
    {
        tkui_raster_surface arrow = *surface;
        tkui_color arrow_text = text;
        int half = tkui_sdl_app_px(window, 5);
        int cx = parts.menu.left + (parts.menu.right - parts.menu.left) / 2;
        int cy = parts.menu.top + (parts.menu.bottom - parts.menu.top) / 2;
        int thickness = tkui_raster_internal_max(1, tkui_sdl_app_px(window, 2));
        arrow.clip.left = tkui_raster_internal_min(
            arrow.clip.right, tkui_raster_internal_max(arrow.clip.left, parts.menu.left));
        if (split && arrow.clip.right > arrow.clip.left)
        {
            int menu_hover = tkui_motion_sample(&node->button->menu_hover_motion, now);
            int menu_press = tkui_motion_sample(&node->button->menu_press_motion, now);
            tkui_color menu_fill = tkui_core_button_fill(&appearance, menu_hover, menu_press);
            tkui_color menu_border = tkui_core_button_border(&appearance, menu_fill);
            /* Both parts of the SplitButton use the same light and full gradient geometry. */
            if (!tkui_sdl_app_sprite_draw_button(&arrow,
                                                 window,
                                                 node,
                                                 &node->state.layout_bounds,
                                                 sprite_state,
                                                 menu_hover,
                                                 menu_press,
                                                 appearance.parent_background,
                                                 &menu_fill) &&
                !tkui_raster_theme_box_gradient(
                    &arrow,
                    &body,
                    tkui_core_button_top(&appearance, menu_fill, menu_press),
                    menu_fill,
                    menu_border,
                    radius,
                    lighting,
                    depth,
                    appearance.enabled && appearance.variant != TKUI_BUTTON_SUBTLE
                        ? TKUI_RELIEF_RAISED - 2 * menu_press
                        : TKUI_RELIEF_FLAT,
                    0))
            {
                return TKUI_SDL_PLATFORM;
            }
            arrow_text = tkui_core_button_text(&appearance, menu_fill);
            /* The divider remains inside the button and does not cross the smoothed outer corners. */
            {
                tkui_core_rect separator = parts.menu;
                int inset = tkui_raster_internal_min(tkui_sdl_app_px(window, 8),
                                                     (separator.bottom - separator.top) / 2);
                separator.right = tkui_raster_internal_min(
                    separator.right, separator.left + tkui_sdl_app_px(window, 1));
                separator.top += inset;
                separator.bottom -= inset;
                if (separator.right > separator.left && separator.bottom > separator.top)
                {
                    tkui_raster_box(&arrow, &separator, border, border, 0);
                }
            }
        }
        half = tkui_raster_internal_min(half, (parts.menu.right - parts.menu.left) / 3);
        half = tkui_raster_internal_min(half, (parts.menu.bottom - parts.menu.top) / 3);
        if (half > 0)
        {
            tkui_raster_point points[3];
            points[0].x = cx - half;
            points[0].y = cy - half / 2;
            points[1].x = cx;
            points[1].y = cy + half / 2;
            points[2].x = cx + half;
            points[2].y = cy - half / 2;
            if (!tkui_raster_stroke(&arrow, &parts.menu, points, thickness, arrow_text))
            {
                return TKUI_SDL_PLATFORM;
            }
        }
    }
    if (node->state.picture.pixels)
    {
        tkui_sdl_app_button *button = node->button;
        tkui_raster_surface clipped = *surface;
        tkui_raster_image image;
        const tkui_button_content_placement *placement = &button->image_layout;
        image.pixels = node->state.picture.pixels;
        image.width = node->state.picture.width;
        image.height = node->state.picture.height;
        image.stride_pixels = (size_t)image.width;
        clipped.clip.left = tkui_raster_internal_max(clipped.clip.left, placement->clip.left);
        clipped.clip.top = tkui_raster_internal_max(clipped.clip.top, placement->clip.top);
        clipped.clip.right = tkui_raster_internal_min(clipped.clip.right, placement->clip.right);
        clipped.clip.bottom = tkui_raster_internal_min(clipped.clip.bottom, placement->clip.bottom);
        if (clipped.clip.right > clipped.clip.left && clipped.clip.bottom > clipped.clip.top &&
            placement->image.right > placement->image.left &&
            placement->image.bottom > placement->image.top &&
            !tkui_raster_image_draw(&clipped,
                                    &image,
                                    &placement->image,
                                    &node->state.layout_bounds,
                                    radius,
                                    appearance.enabled,
                                    0))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
draw_focus:
    if (appearance.enabled && window->input.focused == node->state.id &&
        !text_draw_focus(surface, window, &body, radius, fill))
    {
        return TKUI_SDL_PLATFORM;
    }
    return tkui_caption_view_draw(node->button->view, surface, text) == TKUI_OK ? TKUI_SDL_OK
                                                                                : TKUI_SDL_PLATFORM;
}

/**
 * @brief Draws sprites, themed frames, focus and text while synchronizing live indicators.
 * @param surface Borrowed canvas framebuffer; not NULL, limited to dirty.
 * @param context Borrowed live tkui_window under SDK guard; not NULL.
 * @return SDL_OK or PLATFORM when the invariant of the finished drawing is violated; no user events.
 */
tkui_sdl_status tkui_sdl_app_text_draw(tkui_raster_surface *surface, void *context)
{
    tkui_window *window = (tkui_window *)context;
    tkui_app *app = window->state.app;
    const tkui_theme *theme = &app->state.effective_theme;
    tkui_widget *node;
    int descend;
    uint32_t now = (uint32_t)tkui_sdl_ticks();
    for (node = window; node; node = text_next(node, window, descend))
    {
        tkui_raster_surface clipped = *surface;
        unsigned mask = node->state.style.override_mask;
#ifdef TACTIK_TESTING
        ++tkui_test_draw_visits;
#endif
        /* The cut-off ancestor also limits all daughter drawings. */
        descend = text_clip(&clipped, node);
        if (!node->state.layout_placed || !descend)
        {
            continue;
        }
        if (node->chart)
        {
            if (tkui_sdl_app_chart_draw(&clipped, window, node, now) != TKUI_SDL_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->code)
        {
            if (tkui_sdl_code_draw(node, &clipped) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->state.kind == TKUI_PICTURE_BOX || node->state.kind == TKUI_GIF_ANIMATION)
        {
            tkui_sdl_status status = tkui_sdl_app_picture_draw(&clipped, window, node);
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        if (node->state.kind == TKUI_TOOL_BAR ||
            (node->state.kind == TKUI_SPACER && node->state.tool_bar.separator))
        {
            tkui_sdl_status status =
                tkui_sdl_app_toolbar_draw(&clipped,
                                          window,
                                          node,
                                          text_background(node, app),
                                          text_background(node->state.parent, app));
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        if (node->tab)
        {
            if (tkui_sdl_tab_view_draw(node->tab->view,
                                       &clipped,
                                       now,
                                       window->input.keyboard_active &&
                                           window->input.focused == node->state.id) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->state.kind == TKUI_TAB_VIEW_ITEM)
        {
            /* The frame and background of the page are already drawn by an independent snapshot of its container. */
            continue;
        }
        if (node->picker)
        {
            /* Validation can be changed independently of the layout and does not require a new caption. */
            tkui_sdl_picker_view_invalid(node->picker->view, node->state.validation.invalid);
            /* The field frame already contains the background, frame and UTF-8 caption of the general layout. */
            tkui_sdl_picker_view_enabled(node->picker->view,
                                         tkui_core_tree_enabled(&tkui_sdl_app_tree, node));
            if (tkui_sdl_picker_view_draw(node->picker->view,
                                          &clipped,
                                          (uint32_t)now,
                                          window->input.keyboard_active &&
                                              window->input.focused == node->state.id) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->calendar)
        {
            /* The Calendar frame already contains the background, frame and UTF-8 caption of the general layout. */
            tkui_sdl_calendar_view_enabled(node->calendar->view,
                                           tkui_core_tree_enabled(&tkui_sdl_app_tree, node));
            if (tkui_sdl_calendar_view_draw(node->calendar->view,
                                            &clipped,
                                            (uint32_t)now,
                                            window->input.keyboard_active &&
                                                window->input.focused == node->state.id) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->breadcrumb)
        {
            tkui_color background = !app->state.high_contrast && (mask & TKUI_STYLE_BACKGROUND)
                                        ? node->state.style.background
                                        : app->state.effective_theme.surface;
            tkui_sdl_breadcrumb_view_motion(node->breadcrumb->view,
                                            node->breadcrumb->hover,
                                            node->breadcrumb->pressed,
                                            tkui_core_tree_enabled(&tkui_sdl_app_tree, node),
                                            app->state.animate_controls,
                                            (uint32_t)now);
            if (tkui_sdl_breadcrumb_view_draw(node->breadcrumb->view,
                                              &clipped,
                                              (uint32_t)now,
                                              background,
                                              window->input.keyboard_active &&
                                                  window->input.focused == node->state.id,
                                              node->breadcrumb->current) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->tree)
        {
            /* The finished snapshot saves the dirty clip and the coordinates of the general layout window. */
            tkui_sdl_tree_view *view =
                node->state.tree_view.update_depth ? node->tree->batch_view : node->tree->view;
            tkui_sdl_tree_view_state(view,
                                     tkui_core_tree_enabled(&tkui_sdl_app_tree, node),
                                     !node->state.tree_view.update_depth &&
                                         app->state.animate_controls);
            tkui_sdl_tree_view_focus(
                view,
                window->input.keyboard_active && window->input.focused == node->state.id,
                node->state.tree_view.update_depth ? node->state.tree_view.update_current
                                                   : node->state.tree_view.current);
            if (tkui_sdl_tree_view_draw(view, &clipped, now) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->list)
        {
            /* The snapshot is already placed in the window coordinates; the dirty clip is saved by the renderer. */
            tkui_sdl_list_view_state(node->list->view,
                                     tkui_core_tree_enabled(&tkui_sdl_app_tree, node),
                                     app->state.animate_controls);
            tkui_sdl_list_view_focus(node->list->view,
                                     window->input.keyboard_active &&
                                         window->input.focused == node->state.id,
                                     node->state.list.current);
            tkui_sdl_list_view_sort(
                node->list->view, node->state.list.sort_column, node->state.list.sort_order);
            tkui_sdl_list_view_reorder(node->list->view,
                                       node->state.list.header_mode == TKUI_SDL_LIST_HEADER_DRAGGING
                                           ? node->state.list.header_start_position
                                           : -1,
                                       node->state.list.header_target_position);
            if (tkui_sdl_list_view_draw(node->list->view, &clipped, now) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->state.kind == TKUI_RATING_CONTROL)
        {
            tkui_sdl_status status =
                tkui_sdl_app_rating_draw(&clipped, window, node, text_background(node, app), now);
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        if (node->state.kind == TKUI_SCROLL_VIEW)
        {
            tkui_sdl_status status =
                tkui_sdl_app_scroll_draw(&clipped, window, node, text_background(node, app), now);
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        if (node->state.kind == TKUI_SPLITTER)
        {
            tkui_sdl_status status =
                tkui_sdl_app_splitter_draw(&clipped, window, node, text_background(node, app), now);
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        if (node->slider)
        {
            tkui_sdl_status status =
                tkui_sdl_app_slider_draw(&clipped, window, node, text_background(node, app), now);
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        if (node->state.kind == TKUI_PROGRESS_SPINNER)
        {
            tkui_sdl_status status =
                tkui_sdl_app_spinner_draw(&clipped, window, node, text_background(node, app), now);
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        if (node->progress)
        {
            tkui_sdl_status status = tkui_sdl_app_progress_draw(&clipped, window, node, now);
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        if (node->menu_bar)
        {
            tkui_sdl_menu_paint paint;
            tkui_status status;
            paint.theme = theme;
            paint.style = &node->state.style;
            paint.scale = window->size.display_scale;
            paint.high_contrast = app->state.high_contrast;
            paint.enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
            paint.selected = node->menu_current;
            paint.opened = node->menu_popup ? node->menu_current : -1;
            paint.now = now;
            status = tkui_sdl_menu_bar_view_draw(node->menu_bar,
                                                 &paint,
                                                 text_background(node, app),
                                                 window->input.focused == node->state.id,
                                                 &clipped);
            if (status != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            continue;
        }
        if (node->button)
        {
            tkui_sdl_status status = node->state.kind == TKUI_BADGE
                                         ? text_draw_badge(&clipped, window, node)
                                         : text_draw_button(&clipped, window, node, now);
            if (status != TKUI_SDL_OK)
            {
                return status;
            }
            continue;
        }
        int sprite_drawn = app->sprite_atlas &&
                           tkui_sdl_app_sprite_draw(&clipped,
                                                    window,
                                                    node,
                                                    &node->state.layout_bounds,
                                                    TKUI_SPRITE_BODY,
                                                    tkui_core_tree_enabled(&tkui_sdl_app_tree, node)
                                                        ? TKUI_SPRITE_NORMAL
                                                        : TKUI_SPRITE_DISABLED,
                                                    0,
                                                    0);
        if (node->edit || (!sprite_drawn && (mask & (TKUI_STYLE_BACKGROUND | TKUI_STYLE_BORDER))))
        {
            tkui_core_rect frame = node->state.layout_bounds;
            int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
            int relief = TKUI_RELIEF_FLAT;
            int depth = tkui_sdl_app_px(window, 5);
            int layout_frame =
                node->state.kind == TKUI_COLUMN_LAYOUT || node->state.kind == TKUI_ROW_LAYOUT ||
                node->state.kind == TKUI_GRID_LAYOUT || node->state.kind == TKUI_FORM_LAYOUT;
            tkui_color background =
                node->edit ? !app->state.high_contrast && (mask & TKUI_STYLE_BACKGROUND)
                                 ? node->state.style.background
                                 : theme->surface
                           : text_background(node, app);
            tkui_color border = mask & TKUI_STYLE_BORDER
                                    ? app->state.high_contrast
                                          ? node->edit ? theme->control_border : theme->border
                                          : node->state.style.border
                                : node->edit ? theme->control_border
                                             : background;
            int radius = tkui_sdl_app_px(
                window, mask & TKUI_STYLE_RADIUS ? node->state.style.radius : theme->radius);
            if (enabled && !app->state.high_contrast &&
                theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC)
            {
                if (node->edit)
                {
                    relief = TKUI_RELIEF_INSET;
                }
                else if (layout_frame)
                {
                    int margin = tkui_raster_internal_min(depth, text_padding(window, node) / 2);
                    frame = text_shadow_frame(frame, margin);
                    relief = TKUI_RELIEF_RAISED;
                }
            }
            if (node->state.validation.invalid && enabled)
            {
                /* Both backends use the common error contrast; HC preserves the system color. */
                border = tkui_core_validation_border_color(
                    theme->error, background, app->state.high_contrast);
            }
            if (node->state.kind == TKUI_NUMBER_BOX)
            {
                /* The numeric field uses the same palette as the active native backend. */
                tkui_number_appearance appearance = { theme,
                                                      &node->state.style,
                                                      enabled,
                                                      app->state.high_contrast,
                                                      node->state.validation.invalid };
                tkui_number_colors number = tkui_core_number_colors(&appearance);
                background = number.fill;
                border = number.border;
            }
            if (!sprite_drawn &&
                !tkui_raster_theme_box_gradient(&clipped,
                                                &frame,
                                                background,
                                                background,
                                                border,
                                                radius,
                                                theme,
                                                depth,
                                                relief,
                                                frame.left - node->state.layout_bounds.left))
            {
                return TKUI_SDL_PLATFORM;
            }
            if (node->edit && node->edit->focused && enabled &&
                !text_draw_focus(&clipped, window, &node->state.layout_bounds, radius, background))
            {
                return TKUI_SDL_PLATFORM;
            }
        }
        if (node->label)
        {
            tkui_label_view_colors colors;
            colors.text = !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ? theme->muted
                          : !app->state.high_contrast && (mask & TKUI_STYLE_TEXT)
                              ? node->state.style.text
                              : theme->text;
            colors.selection_background = theme->accent;
            colors.selection_text = theme->accent_text;
            if (tkui_label_view_draw(node->label->view,
                                     &clipped,
                                     &colors,
                                     node->label->control &&
                                         window->input.focused == node->state.id) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
        }
        if (node->edit)
        {
            tkui_sdl_edit_colors colors;
            int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
            colors.value.text = !enabled ? theme->muted
                                : !app->state.high_contrast && (mask & TKUI_STYLE_TEXT)
                                    ? node->state.style.text
                                    : theme->text;
            if (node->state.kind == TKUI_NUMBER_BOX)
            {
                tkui_number_appearance appearance = { theme,
                                                      &node->state.style,
                                                      enabled,
                                                      app->state.high_contrast,
                                                      node->state.validation.invalid };
                colors.value.text = tkui_core_number_colors(&appearance).text;
            }
            colors.value.selection_background = theme->accent;
            colors.value.selection_text = theme->accent_text;
            colors.value.caret = colors.value.text;
            colors.placeholder = theme->muted;
            if (tkui_sdl_edit_control_draw(
                    node->edit->control,
                    &clipped,
                    &colors,
                    (node->state.kind != TKUI_COMBO_BOX || node->state.combo.editable) &&
                        node->edit->caret_visible) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
            if (node->state.kind == TKUI_COMBO_BOX)
            {
                tkui_core_rect bounds = node->state.layout_bounds;
                int x = bounds.right - tkui_sdl_app_px(window, 14);
                int y = bounds.top + (bounds.bottom - bounds.top) / 2;
                int half = tkui_sdl_app_px(window, 4);
                tkui_raster_point points[3] = { { x - half, y - half / 2 },
                                                { x, y + half / 2 },
                                                { x + half, y - half / 2 } };
                int thickness = tkui_sdl_app_px(window, 1);
                if (!tkui_raster_stroke(&clipped,
                                        &bounds,
                                        points,
                                        thickness > 0 ? thickness : 1,
                                        colors.value.text))
                {
                    return TKUI_SDL_PLATFORM;
                }
            }
            if (node->state.kind == TKUI_NUMBER_BOX &&
                tkui_sdl_app_number_draw(node, &clipped, (uint32_t)now) != TKUI_OK)
            {
                return TKUI_SDL_PLATFORM;
            }
        }
    }
    return TKUI_SDL_OK;
}
