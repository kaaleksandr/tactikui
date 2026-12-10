/** @file tkui_sdl_app_scroll.c @brief Public ScrollView, stripes and smooth scrolling SDL. */
#include "tkui_sdl_app_scroll_internal.h"
#include <limits.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_text_internal.h"
#include <tactik/core/tkui_hit.h>
#include <tactik/core/tkui_theme.h>
#include <tactik/core/tkui_raster_marks.h>
#endif

/**
 * @brief Checks the flow, lifetime, and view before reading the ScrollView state.
 * @param node Borrowed handle or NULL.
 * @return OK or error; base build without text returns UNSUPPORTED.
 */
static tkui_status scroll_check(const tkui_widget *node)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (node->state.kind != TKUI_SCROLL_VIEW)
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    return tkui_sdl_app_remember(node->state.app, TKUI_OK);
#else
    return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Limits the character offset to the available non-negative range.
 * @param value The requested position in physical pixels.
 * @param maximum Non-negative upper limit.
 * @return Position 0..maximum without overflow.
 */
#ifdef TACTIK_SDL_APP_TEXT
static int scroll_clamp(int64_t value, int maximum)
{
    return value < 0 ? 0 : value > maximum ? maximum : (int)value;
}
#endif

/**
 * @brief Reads the maximum physical position of the allowed axis.
 * @param node Live ScrollView with placed geometry, not NULL.
 * @param vertical Zero selects the horizontal axis, one the vertical axis.
 * @return Non-negative position; disabled axis returns zero.
 */
int tkui_sdl_app_scroll_limit(const tkui_widget *node, int vertical)
{
    int extent = vertical ? node->scroll.height : node->scroll.width;
    int page = vertical ? node->scroll.page.bottom - node->scroll.page.top
                        : node->scroll.page.right - node->scroll.page.left;
    return (node->scroll.axes & (vertical ? 2 : 1)) && extent > page ? extent - page : 0;
}

/**
 * @brief Converts the physical size to DIP by the confirmed window scale.
 * @param node Borrowed node of live window, not NULL.
 * @param pixels A non-negative length in physical pixels.
 * @return Rounded DIP 0..INT_MAX; does not create resources.
 */
static int scroll_dip(const tkui_widget *node, int pixels)
{
    const tkui_window *window = (const tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    double value = pixels / (double)window->size.display_scale;
    return value >= INT_MAX ? INT_MAX : !(value > 0) ? 0 : (int)(value + 0.5);
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Places the scrolled contents within the previous container boundaries.
 * @param window Live window under SDK guard outside of change package, not NULL.
 * @param node The borrowed ScrollView of this window with the new offset is not NULL.
 * @param dirty Required physical boundary exit for redrawing after success.
 * @return OK or error of preparation with the previous geometry of the descendants.
 */
static tkui_status scroll_place_content(tkui_window *window,
                                        tkui_widget *node,
                                        tkui_core_rect *dirty)
{
    /* The deferred positioning of the window can change the viewport itself and its scroll limits. */
    tkui_widget *root = node->state.layout_placed && !window->state.layout_pending ? node : window;
    return tkui_sdl_app_text_relayout_region(window, root, dirty);
}
#endif

/**
 * @brief Applies a scroll target or axis change and updates hit testing after layout.
 * @param node A live ScrollView under external lifetime guard or public check is not NULL.
 * @param axes Mask of allowed axes: 1 horizontal, 2 vertical.
 * @param x Requested horizontal physical position, limited by range.
 * @param y The requested vertical physical position, limited by the range.
 * @param animate A non-zero value allows the transition from the current drawing.
 * @return OK or error; failure to prepare preserves properties, geometry, and committed
 * resources. Input refresh can report an SDK error after the new geometry is committed.
 */
static tkui_status scroll_apply(tkui_widget *node, int axes, int64_t x, int64_t y, int animate)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = node->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    tkui_sdl_app_scroll previous = node->scroll;
    tkui_core_rect dirty = node->state.layout_bounds;
    tkui_sdl_app_sdk_guard guard;
    tkui_status status;
    int placed = 0;
    uint32_t now = (uint32_t)tkui_sdl_ticks();
    int next_x = scroll_clamp(x, axes & 1 ? tkui_sdl_app_scroll_limit(node, 0) : 0);
    int next_y = scroll_clamp(y, axes & 2 ? tkui_sdl_app_scroll_limit(node, 1) : 0);
    if (previous.axes == axes && previous.x == next_x && previous.y == next_y &&
        previous.visual_x == next_x && previous.visual_y == next_y && !previous.motion_x.duration &&
        !previous.motion_y.duration)
    {
        return tkui_sdl_app_remember(app, TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    node->scroll.axes = axes;
    node->scroll.x = next_x;
    node->scroll.y = next_y;
    animate = animate && app->state.animate_controls && !app->state.high_contrast &&
              window->input.visible && tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
              tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    if (animate)
    {
        tkui_scroll_channel_retarget(&node->scroll.motion_x, next_x, now);
        tkui_scroll_channel_retarget(&node->scroll.motion_y, next_y, now);
        node->scroll.visual_x = (int)tkui_scroll_channel_sample(&node->scroll.motion_x, now);
        node->scroll.visual_y = (int)tkui_scroll_channel_sample(&node->scroll.motion_y, now);
    }
    else
    {
        node->scroll.visual_x = next_x;
        node->scroll.visual_y = next_y;
        node->scroll.motion_x.from = node->scroll.motion_x.target = next_x;
        node->scroll.motion_y.from = node->scroll.motion_y.target = next_y;
        node->scroll.motion_x.duration = node->scroll.motion_y.duration = 0;
    }
    if (window->state.update_depth)
    {
        /* The package publishes all geometry once; axes do not require new resources until end_update. */
        window->state.layout_pending = 1;
        status = TKUI_OK;
    }
    else if (previous.axes != axes)
    {
        status = tkui_sdl_app_text_relayout_atomic(window);
        placed = status == TKUI_OK;
    }
    else if (previous.dirty || previous.visual_x != node->scroll.visual_x ||
             previous.visual_y != node->scroll.visual_y || window->state.layout_pending)
    {
        node->scroll.dirty = 0;
        status = scroll_place_content(window, node, &dirty);
        placed = status == TKUI_OK;
    }
    else
    {
        /* The first frame of the transition changes the target, but the child elements are still in the same position. */
        status = tkui_sdl_app_menu_cancel_branch(window);
    }
    if (status != TKUI_OK)
    {
        node->scroll = previous;
    }
    else
    {
        /* Changing axes changes the positioning; normal positioning is limited to viewports and strips. */
        tkui_sdl_canvas_invalidate(window->canvas, previous.axes == axes ? &dirty : NULL);
        if (placed)
        {
            /* An immediate scroll has no later animation frame to update a stationary pointer. */
            status = tkui_sdl_app_refresh_input(window);
        }
    }
    tkui_sdl_app_sdk_leave(app, guard);
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)node;
    (void)axes;
    (void)x;
    (void)y;
    (void)animate;
    return TKUI_ERROR_UNSUPPORTED;
#endif
}

/**
 * @brief Enables scroll axes and immediately reset disabled offsets.
 * @param node Live ScrollView UI thread or NULL.
 * @param horizontal A non-zero value allows the horizontal axis.
 * @param vertical A non-zero value allows the vertical axis.
 * @return OK or placement/SDK error; failure to prepare preserves previous axes.
 */
tkui_status tkui_scroll_view_set_axes(tkui_widget *node, int horizontal, int vertical)
{
    tkui_status status = scroll_check(node);
    int axes = (horizontal ? 1 : 0) | (vertical ? 2 : 0);
    if (status != TKUI_OK || node->scroll.axes == axes)
    {
        return status;
    }
    return scroll_apply(node, axes, node->scroll.x, node->scroll.y, 0);
}

/**
 * @brief Reads the resolution of two axes without allocations.
 * @param node Live ScrollView UI thread or NULL.
 * @param horizontal Optional output 0/1; at least one output is mandatory.
 * @param vertical Optional separate output 0/1.
 * @return OK or check error; error saves output.
 */
tkui_status tkui_scroll_view_get_axes(const tkui_widget *node, int *horizontal, int *vertical)
{
    tkui_status status = scroll_check(node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!horizontal && !vertical)
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (horizontal)
    {
        *horizontal = (node->scroll.axes & 1) != 0;
    }
    if (vertical)
    {
        *vertical = (node->scroll.axes & 2) != 0;
    }
    return TKUI_OK;
}

/**
 * @brief Specifies an immediate shift of the content without changing the focus and CHANGE.
 * @param node Live ScrollView UI thread or NULL.
 * @param x Non-negative horizontal DIP position; range-limited.
 * @param y Non-negative vertical DIP position; limited by range.
 * @return OK or error with the previous drawing and logical position saved.
 */
tkui_status tkui_scroll_view_set_offset(tkui_widget *node, int x, int y)
{
    tkui_window *window;
    tkui_status status = scroll_check(node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (x < 0 || y < 0)
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    return scroll_apply(
        node, node->scroll.axes, tkui_sdl_app_px(window, x), tkui_sdl_app_px(window, y), 0);
}

/**
 * @brief Reads the logical target position of the content in the DIP without allocations.
 * @param node Live ScrollView UI thread or NULL.
 * @param x Optional horizontal exit; at least one exit is required.
 * @param y Optional separate vertical position output.
 * @return OK or check error; outputs are saved if error.
 */
tkui_status tkui_scroll_view_get_offset(const tkui_widget *node, int *x, int *y)
{
    tkui_status status = scroll_check(node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!x && !y)
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (x)
    {
        *x = scroll_dip(node, node->scroll.x);
    }
    if (y)
    {
        *y = scroll_dip(node, node->scroll.y);
    }
    return TKUI_OK;
}

/**
 * @brief Reads the size of the padded content in the DIP.
 * @param node Live ScrollView UI thread or NULL.
 * @param width Optional width output; at least one output is required.
 * @param height Optional separate height output.
 * @return OK or check error; outputs are saved if error.
 */
tkui_status tkui_scroll_view_get_content_size(const tkui_widget *node, int *width, int *height)
{
    tkui_status status = scroll_check(node);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!width && !height)
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (width)
    {
        *width = scroll_dip(node, node->scroll.width);
    }
    if (height)
    {
        *height = scroll_dip(node, node->scroll.height);
    }
    return TKUI_OK;
}

/**
 * @brief Calculates the minimum axis shift that opens the accessible edge of the child.
 * @param begin The beginning of the child in the physical coordinates of the canvas.
 * @param end Non-inclusive end of the offspring.
 * @param leading Start of accessible viewport with padding.
 * @param trailing End of accessible viewport with padding, not less than leading.
 * @return Significant correction to the visual position; large offspring opens the nearest edge.
 */
static int64_t scroll_reveal_delta(int begin, int end, int leading, int trailing)
{
    if (begin < leading)
    {
        return (int64_t)begin - leading;
    }
    if (end > trailing)
    {
        int64_t first = (int64_t)begin - leading;
        int64_t last = (int64_t)end - trailing;
        return first < last ? first : last;
    }
    return 0;
}

/**
 * @brief Opens the child from the internal ScrollView to the specified one without changing the focus.
 * @param node Live ScrollView UI thread or NULL.
 * @param child A visible placed strict child of the same tree, not NULL.
 * @return OK or check/atomic placement error; wrong string does not change position.
 */
static tkui_status scroll_reveal(tkui_widget *node, tkui_widget *child)
{
    tkui_widget *ancestor;
    tkui_window *window;
    tkui_status status = TKUI_OK;
    if (!child || child == node || child->state.app != node->state.app || child->state.dead ||
        !child->state.layout_placed ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, child, NULL, NULL))
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
    for (ancestor = child->state.parent; ancestor && ancestor != node;
         ancestor = ancestor->state.parent)
    {
        /* First we check the whole chain without side changes of nested viewports. */
    }
    if (!ancestor)
    {
        return tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
    window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    for (ancestor = child->state.parent; ancestor; ancestor = ancestor->state.parent)
    {
        if (ancestor->state.kind == TKUI_SCROLL_VIEW)
        {
            int padding = tkui_sdl_app_px(window,
                                          ancestor->state.style.override_mask & TKUI_STYLE_PADDING
                                              ? ancestor->state.style.padding
                                              : ancestor->state.layout.padding);
            tkui_core_rect page = ancestor->scroll.page;
            int right = page.right - padding, bottom = page.bottom - padding;
            int64_t x =
                ancestor->scroll.visual_x +
                scroll_reveal_delta(child->state.layout_bounds.left,
                                    child->state.layout_bounds.right,
                                    page.left + padding,
                                    right < page.left + padding ? page.left + padding : right);
            int64_t y =
                ancestor->scroll.visual_y +
                scroll_reveal_delta(child->state.layout_bounds.top,
                                    child->state.layout_bounds.bottom,
                                    page.top + padding,
                                    bottom < page.top + padding ? page.top + padding : bottom);
            status = scroll_apply(ancestor, ancestor->scroll.axes, x, y, 0);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        if (ancestor == node)
        {
            break;
        }
    }
    return tkui_sdl_app_remember(node->state.app, TKUI_OK);
}

/**
 * @brief Opens the child in the tested ScrollView without changing the focus.
 * @param node Live ScrollView UI thread or NULL.
 * @param child Visible placed strict child, not NULL; ownership is retained.
 * @return OK or argument, thread, or atomic placement error.
 */
tkui_status tkui_scroll_view_scroll_into_view(tkui_widget *node, tkui_widget *child)
{
    tkui_status status = scroll_check(node);
    return status == TKUI_OK ? scroll_reveal(node, child) : status;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Calculates the track and proportional runner of a single lane.
 * @param node A live embedded ScrollView, not NULL.
 * @param window Scale window, not NULL.
 * @param vertical Zero selects the horizontal axis, one the vertical axis.
 * @param track Required output of the track in the canvas coordinates.
 * @param thumb A separate runner outlet is mandatory.
 * @return 1 for a non-empty range bar, otherwise 0.
 */
static int scroll_parts(const tkui_widget *node,
                        const tkui_window *window,
                        int vertical,
                        tkui_core_rect *track,
                        tkui_core_rect *thumb)
{
    int page = vertical ? node->scroll.page.bottom - node->scroll.page.top
                        : node->scroll.page.right - node->scroll.page.left;
    int total = vertical ? node->scroll.height : node->scroll.width;
    int position = vertical ? node->scroll.visual_y : node->scroll.visual_x;
    int length, offset, minimum = tkui_sdl_app_px(window, 18);
    if (!(node->scroll.bars & (vertical ? 2 : 1)) || page <= 0 || total <= page)
    {
        return 0;
    }
    *track = node->state.layout_bounds;
    if (vertical)
    {
        track->left = node->scroll.page.right;
        track->bottom = node->scroll.page.bottom;
    }
    else
    {
        track->top = node->scroll.page.bottom;
        track->right = node->scroll.page.right;
    }
    if (track->right <= track->left || track->bottom <= track->top)
    {
        return 0;
    }
    length = (int)tkui_scroll_divide((int64_t)page * page, total);
    length = length < minimum ? minimum : length;
    length = length > page ? page : length;
    offset = (int)tkui_scroll_divide((int64_t)position * (page - length), total - page);
    *thumb = *track;
    if (vertical)
    {
        thumb->top += offset;
        thumb->bottom = thumb->top + length;
    }
    else
    {
        thumb->left += offset;
        thumb->right = thumb->left + length;
    }
    return 1;
}

/**
 * @brief Draws the scrollbar thumbs and their current relief within the dirty clip.
 * @param surface Borrowed framebuffer, not NULL.
 * @param window Borrowed scale window, not NULL.
 * @param node Borrowed ScrollView, not NULL.
 * @param background Resolved parent RGB used for the track and focus glow.
 * @param now Milliseconds of visual transition by module 2^32.
 * @return SDL_OK or PLATFORM when the general rendering is not working.
 */
tkui_sdl_status tkui_sdl_app_scroll_draw(tkui_raster_surface *surface,
                                         tkui_window *window,
                                         tkui_widget *node,
                                         tkui_color background,
                                         uint32_t now)
{
    const tkui_theme *theme = &node->state.app->state.effective_theme;
    int high_contrast = node->state.app->state.high_contrast;
    int enabled = tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
    int vertical;
    if (!tkui_raster_box(surface, &node->state.layout_bounds, background, background, 0))
    {
        return TKUI_SDL_PLATFORM;
    }
    for (vertical = 0; vertical < 2; ++vertical)
    {
        tkui_core_rect track, thumb;
        tkui_color fill = enabled ? theme->control_border : theme->muted;
        int relief = TKUI_RELIEF_FLAT;
        int inset = tkui_sdl_app_px(window, 3);
        int radius =
            tkui_sdl_app_px(window,
                            !high_contrast && (node->state.style.override_mask & TKUI_STYLE_RADIUS)
                                ? node->state.style.radius
                                : theme->radius);
        if (!scroll_parts(node, window, vertical, &track, &thumb))
        {
            continue;
        }
        if (!high_contrast && (node->state.style.override_mask & TKUI_STYLE_BORDER))
        {
            fill = node->state.style.border;
        }
        if (enabled)
        {
            int hover = tkui_motion_sample(&node->state.button_hover_motion[vertical], now);
            int pressed = tkui_motion_sample(&node->state.button_press_motion[vertical], now);
            relief = (170 + hover / 3) * (255 - pressed) / 255 - pressed;
            fill = tkui_core_color_mix(fill, theme->accent, (unsigned)hover / 3);
            fill = tkui_core_color_mix(fill, theme->accent, (unsigned)pressed / 2);
            if (!(node->state.style.override_mask & TKUI_STYLE_BORDER) || high_contrast)
            {
                fill = tkui_core_contrast_color(theme, high_contrast, fill, background, 3.0);
            }
        }
        thumb.left += inset;
        thumb.top += inset;
        thumb.right -= inset;
        thumb.bottom -= inset;
        if (thumb.right > thumb.left && thumb.bottom > thumb.top &&
            !tkui_raster_theme_box(surface,
                                   &thumb,
                                   fill,
                                   fill,
                                   radius,
                                   high_contrast ? NULL : theme,
                                   inset / 2,
                                   relief))
        {
            return TKUI_SDL_PLATFORM;
        }
    }
    if (enabled && window->input.keyboard_active && window->input.focused == node->state.id &&
        !tkui_raster_focus(surface,
                           &node->scroll.page,
                           0,
                           window->size.display_scale,
                           theme,
                           background,
                           high_contrast))
    {
        return TKUI_SDL_PLATFORM;
    }
    return TKUI_SDL_OK;
}

/**
 * @brief Passes the unabsorbed wheel to the nearest ScrollView with available range.
 * @param node Borrowing source node, not NULL.
 * @param window A live held window, not NULL.
 * @param vertical Zero for horizontal axis, one for vertical axis.
 * @param delta Steps of the selected axis right/down; infinite value is ignored.
 * @return 1 when delta is consumed, otherwise 0 on the edge of all ancestors.
 */
static int scroll_wheel_axis(tkui_widget *node, tkui_window *window, int vertical, double delta)
{
    const tkui_system_preferences *preferences = &node->state.app->preferences;
    if (!tkui_core_number_finite(delta) || !delta)
    {
        return 0;
    }
    for (; node; node = node->state.parent)
    {
        tkui_sdl_app_scroll *scroll = &node->scroll;
        int limit, position, next;
        double value, remainder;
        uint32_t lines = vertical ? preferences->wheel_lines : preferences->wheel_chars;
        if (node->state.kind != TKUI_SCROLL_VIEW ||
            !tkui_core_tree_enabled(&tkui_sdl_app_tree, node))
        {
            continue;
        }
        limit = tkui_sdl_app_scroll_limit(node, vertical);
        position = vertical ? scroll->y : scroll->x;
        if (!limit || (delta < 0 && position == 0) || (delta > 0 && position == limit))
        {
            continue;
        }
        if (!lines)
        {
            return 1;
        }
        value = lines == UINT32_MAX
                    ? vertical ? scroll->page.bottom - scroll->page.top
                               : scroll->page.right - scroll->page.left
                    : (double)(lines > 100 ? 100 : lines) * tkui_sdl_app_px(window, 16);
        remainder = vertical ? scroll->wheel_y : scroll->wheel_x;
        value = position + remainder + delta * value;
        value = value < 0 ? 0 : value > limit ? limit : value;
        next = (int)value;
        window->input_status = scroll_apply(
            node, scroll->axes, vertical ? scroll->x : next, vertical ? next : scroll->y, 1);
        if (window->input_status == TKUI_OK)
        {
            if (vertical)
            {
                scroll->wheel_y = value - next;
            }
            else
            {
                scroll->wheel_x = value - next;
            }
        }
        return 1;
    }
    return 0;
}

/**
 * @brief Passes both axes of the unabsorbed wheel to the nearest available ScrollView independently.
 * @param node Borrowing source node, not NULL.
 * @param event Borrowed WHEEL snapshot, not NULL; Shift moves the vertical delta to X.
 * @param window A live held window, not NULL.
 * @return 1 if at least one delta is consumed, otherwise 0 on the edge of all ancestors.
 */
int tkui_sdl_app_scroll_wheel(tkui_widget *node, const tkui_sdl_event *event, tkui_window *window)
{
    double dx = event->delta_x;
    double dy = -event->delta_y;
    int handled;
    if (event->modifiers & TKUI_SDL_MOD_SHIFT)
    {
        dx += dy;
        dy = 0;
    }
    handled = scroll_wheel_axis(node, window, 1, dy);
    if (window->input_status == TKUI_OK)
    {
        handled |= scroll_wheel_axis(node, window, 0, dx);
    }
    return handled;
}

/**
 * @brief Finds the strip under the pointer by the current geometry without changing the router.
 * @param node Borrowed ScrollView, not NULL.
 * @param window Borrowed scale window, not NULL.
 * @param logical_x The horizontal coordinate of the pointer in units SDL.
 * @param logical_y The vertical coordinate of the pointer in units SDL.
 * @return 1 for horizontal lane, 2 for vertical, 0 off-lane/incorrect coordinate.
 */
static int scroll_pointer_axis(const tkui_widget *node,
                               const tkui_window *window,
                               float logical_x,
                               float logical_y)
{
    int32_t x, y;
    int vertical;
    if (!tkui_core_point_to_pixels(logical_x,
                                   logical_y,
                                   window->size.width,
                                   window->size.height,
                                   window->size.pixel_width,
                                   window->size.pixel_height,
                                   &x,
                                   &y))
    {
        return 0;
    }
    for (vertical = 0; vertical < 2; ++vertical)
    {
        tkui_core_rect track, thumb;
        if (scroll_parts(node, window, vertical, &track, &thumb) && x >= track.left &&
            x < track.right && y >= track.top && y < track.bottom)
        {
            return vertical ? 2 : 1;
        }
    }
    return 0;
}

/**
 * @brief Updates the internal hover axis against the published geometry and pointer snapshot window.
 * @param node The held ScrollView of the UI thread is not NULL; ownership does not change.
 * @return It does not return anything; it does not change the hover/capture router and does not call callbacks.
 */
void tkui_sdl_app_scroll_update_hover(tkui_widget *node)
{
    const tkui_window *window = (const tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
    node->scroll.hover_axis =
        window->input.pointer_valid
            ? scroll_pointer_axis(node, window, window->input.pointer_x, window->input.pointer_y)
            : 0;
}

/**
 * @brief Handles keys and pointer gesture bars under router guards.
 * @param node Live ScrollView, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window A live held window, not NULL.
 * @return 1 for the absorbed command; properties and scroll do not create CHANGE.
 */
int tkui_sdl_app_scroll_notify(tkui_widget *node,
                               tkui_sdl_input_notice notice,
                               const tkui_sdl_event *event,
                               tkui_window *window)
{
    tkui_sdl_app_scroll *scroll = &node->scroll;
    int32_t x, y;
    int vertical;
    if (notice == TKUI_SDL_INPUT_FOCUS_LOST ||
        (notice == TKUI_SDL_INPUT_REDRAW && window->input.captured != node->state.id))
    {
        scroll->drag_axis = 0;
        scroll->pressed_axis = 0;
    }
    if (notice != TKUI_SDL_INPUT_EVENT || !event)
    {
        tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
        return 0;
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_MOVE || event->type == TKUI_SDL_EVENT_WHEEL ||
        event->type == TKUI_SDL_EVENT_POINTER_DOWN || event->type == TKUI_SDL_EVENT_POINTER_UP)
    {
        tkui_sdl_app_motion_update(node, (uint32_t)tkui_sdl_ticks());
        tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
    }
    if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
    {
        int64_t next_x = scroll->x, next_y = scroll->y;
        int step = tkui_sdl_app_px(window, 16);
        switch (event->key)
        {
            case TKUI_SDL_KEY_UP:
                next_y -= step;
                break;
            case TKUI_SDL_KEY_DOWN:
                next_y += step;
                break;
            case TKUI_SDL_KEY_LEFT:
                next_x -= step;
                break;
            case TKUI_SDL_KEY_RIGHT:
                next_x += step;
                break;
            case TKUI_SDL_KEY_PAGE_UP:
                next_y -= scroll->page.bottom - scroll->page.top;
                break;
            case TKUI_SDL_KEY_PAGE_DOWN:
                next_y += scroll->page.bottom - scroll->page.top;
                break;
            case TKUI_SDL_KEY_HOME:
                next_y = 0;
                break;
            case TKUI_SDL_KEY_END:
                next_y = tkui_sdl_app_scroll_limit(node, 1);
                break;
            default:
                return 0;
        }
        window->input_status = scroll_apply(node, scroll->axes, next_x, next_y, 1);
        return 1;
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT)
    {
        scroll->drag_axis = 0;
        scroll->pressed_axis = 0;
        return 0;
    }
    if (!tkui_core_point_to_pixels(event->x,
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
    if (event->type == TKUI_SDL_EVENT_POINTER_MOVE && scroll->drag_axis &&
        window->input.captured == node->state.id)
    {
        tkui_core_rect track, thumb;
        int coordinate, origin, travel, position;
        vertical = scroll->drag_axis == 2;
        if (!scroll_parts(node, window, vertical, &track, &thumb))
        {
            return 1;
        }
        coordinate = vertical ? y : x;
        origin = vertical ? track.top : track.left;
        travel = vertical ? track.bottom - track.top - (thumb.bottom - thumb.top)
                          : track.right - track.left - (thumb.right - thumb.left);
        position = scroll_clamp((int64_t)coordinate - origin - scroll->drag_grip, travel);
        position = travel > 0
                       ? (int)tkui_scroll_divide(
                             (int64_t)position * tkui_sdl_app_scroll_limit(node, vertical), travel)
                       : 0;
        window->input_status = scroll_apply(node,
                                            scroll->axes,
                                            vertical ? scroll->x : position,
                                            vertical ? position : scroll->y,
                                            0);
        return 1;
    }
    if (event->type != TKUI_SDL_EVENT_POINTER_DOWN || event->button != TKUI_SDL_BUTTON_LEFT)
    {
        return 0;
    }
    for (vertical = 0; vertical < 2; ++vertical)
    {
        tkui_core_rect track, thumb;
        int coordinate = vertical ? y : x;
        if (scroll_parts(node, window, vertical, &track, &thumb) && x >= track.left &&
            x < track.right && y >= track.top && y < track.bottom)
        {
            scroll->pressed_axis = vertical ? 2 : 1;
            int start = vertical ? thumb.top : thumb.left;
            int end = vertical ? thumb.bottom : thumb.right;
            if (coordinate >= start && coordinate < end)
            {
                /* Router sets capture immediately after RAW; move starts with next MOVE. */
                scroll->drag_axis = vertical ? 2 : 1;
                scroll->drag_grip = coordinate - start;
            }
            else
            {
                int page = vertical ? track.bottom - track.top : track.right - track.left;
                int64_t next = (int64_t)(vertical ? scroll->y : scroll->x) +
                               (coordinate < start ? -page : page);
                window->input_status = scroll_apply(node,
                                                    scroll->axes,
                                                    vertical ? scroll->x : next,
                                                    vertical ? next : scroll->y,
                                                    0);
            }
            return 0;
        }
    }
    return 0;
}

/**
 * @brief Updates channels and deadline, placing content only when the pixel position changes.
 * @param window The held UI thread window, not NULL.
 * @param now SDL monotonous milliseconds.
 * @param deadline The mandatory minimum of the next awakening.
 * @return OK or placement/SDK error; failure to prepare preserves previous resources.
 */
tkui_status tkui_sdl_app_scroll_frame(tkui_window *window, uint64_t now, uint64_t *deadline)
{
    tkui_widget *node;
    for (node = window; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
        tkui_sdl_app_scroll previous;
        tkui_core_rect dirty;
        int active, allowed;
        tkui_status status;
        if (node->state.kind != TKUI_SCROLL_VIEW ||
            (!node->scroll.motion_x.duration && !node->scroll.motion_y.duration &&
             !node->scroll.dirty))
        {
            continue;
        }
        previous = node->scroll;
        allowed = node->state.app->state.animate_controls &&
                  !node->state.app->state.high_contrast && window->input.visible &&
                  tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                  tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
        active =
            tkui_scroll_channel_retarget(&node->scroll.motion_x, node->scroll.x, (uint32_t)now);
        active |=
            tkui_scroll_channel_retarget(&node->scroll.motion_y, node->scroll.y, (uint32_t)now);
        if (!allowed)
        {
            node->scroll.motion_x.duration = node->scroll.motion_y.duration = 0;
            active = 0;
        }
        node->scroll.visual_x =
            (int)tkui_scroll_channel_sample(&node->scroll.motion_x, (uint32_t)now);
        node->scroll.visual_y =
            (int)tkui_scroll_channel_sample(&node->scroll.motion_y, (uint32_t)now);
        if (active)
        {
            uint64_t next = now > UINT64_MAX - 15 ? UINT64_MAX : now + 15;
            if (*deadline > next)
            {
                *deadline = next;
            }
        }
        /* Dirty requires geometry to be published even if the positions match, for example after an
           animation is cancelled. */
        if (!previous.dirty && previous.visual_x == node->scroll.visual_x &&
            previous.visual_y == node->scroll.visual_y)
        {
            continue;
        }
        node->scroll.dirty = 0;
        status = scroll_place_content(window, node, &dirty);
        if (status != TKUI_OK)
        {
            node->scroll = previous;
            return status;
        }
        tkui_sdl_canvas_invalidate(window->canvas, &dirty);
        /* Update the hover to the new drawing, including the final frame without the next scroll deadline. */
        status = tkui_sdl_app_refresh_input(window);
        if (status != TKUI_OK || window->state.dead)
        {
            return status;
        }
        status = tkui_sdl_app_motion_frame(window, now, deadline);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Immediately opens the focused node in all nested viewports.
 * @param node Live component or NULL; no user callbacks are called.
 * @return Returns nothing; the error is stored in the application.
 */
void tkui_sdl_app_scroll_reveal_focus(tkui_widget *node)
{
    tkui_widget *ancestor, *outer = NULL;
    if (!node || node->state.dead || !node->state.layout_placed)
    {
        return;
    }
    for (ancestor = node->state.parent; ancestor; ancestor = ancestor->state.parent)
    {
        if (ancestor->state.kind == TKUI_SCROLL_VIEW)
        {
            outer = ancestor;
        }
    }
    if (outer)
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, node);
        window->input_status = scroll_reveal(outer, node);
    }
}
#endif
