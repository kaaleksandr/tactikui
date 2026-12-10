/** @file tkui_sdl_app_toolbar.c @brief Adaptation of the general geometry of the Toolbar to SDL canvas. */
#include "tkui_sdl_app_toolbar_internal.h"
#include <tactik/core/tkui_toolbar_layout.h>
#include <tactik/core/tkui_layout.h>
#include <tactik/core/tkui_toolbar_input.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_text_internal.h"
#endif
#include <SDL3/SDL.h>
#include <string.h>

#ifdef TACTIK_SDL_APP_TEXT
tkui_status tkui_sdl_app_toolbar_prepare(tkui_widget *node, const tkui_window *window)
{
    tkui_app *app = node->state.app;
    tkui_widget *button = (tkui_widget *)tkui_alloc(sizeof(*button));
    const char *path = SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_FONT");
    if (!button)
    {
        return TKUI_ERROR_MEMORY;
    }
    /* Two IDs are reserved by one factory; they are not visible to the application until commit. */
    tkui_widget_state_init(&button->state, app, node, TKUI_BUTTON, node->state.id + 1);
    node->state.first_child = button;
    node->state.last_child = button;
    node->state.tool_bar.overflow_button_id = button->state.id;
    node->state.layout.width = TKUI_FILL;
    node->state.layout.padding = 4;
    node->state.layout.gap = 2;
    button->state.tool_bar.internal = 1;
    button->state.tool_bar.hidden = 1;
    button->state.button.variant = TKUI_BUTTON_SUBTLE;
    button->state.focus_policy = TKUI_FOCUS_STRONG;
    button->state.text_align = TKUI_TEXT_CENTER;
    /* The hint explains the period and belongs to the child service until it is destroyed. */
    button->tooltip = (char *)tkui_alloc(sizeof("More commands"));
    if (!button->tooltip)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(button->tooltip, "More commands", sizeof("More commands"));
    button->measure = tkui_sdl_app_button_measure_leaf;
    {
        tkui_status status = tkui_sdl_app_button_create(app->font_cache,
                                                        "\xE2\x8B\xAF",
                                                        &app->state.effective_theme,
                                                        &button->state.style,
                                                        window->size.display_scale,
                                                        app->state.high_contrast,
                                                        path && *path ? path : NULL,
                                                        0,
                                                        0,
                                                        &button->button);
        button->measure_context = button->button;
        return status;
    }
}
#endif

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Draws the toolbar surface or separator in its dirty region.
 * @param surface Borrowed framebuffer clipped to the widget and dirty region, not NULL.
 * @param window Borrowed window with the current display scale, not NULL.
 * @param node Borrowed live toolbar or separator, not NULL.
 * @param background Resolved widget RGB color including style overrides.
 * @param parent_background Resolved parent RGB color exposed at rounded corners.
 * @return SDL_OK or SDL_PLATFORM if the layout or raster operation fails.
 */
tkui_sdl_status tkui_sdl_app_toolbar_draw(tkui_raster_surface *surface,
                                          const tkui_window *window,
                                          const tkui_widget *node,
                                          tkui_color background,
                                          tkui_color parent_background)
{
    const tkui_app *app = node->state.app;
    const tkui_theme *theme = &app->state.effective_theme;
    unsigned mask = app->state.high_contrast ? 0 : node->state.style.override_mask;
    tkui_color border = mask & TKUI_STYLE_BORDER ? node->state.style.border : theme->border;
    if (node->state.kind == TKUI_TOOL_BAR)
    {
        int radius = tkui_sdl_app_px(
            window, mask & TKUI_STYLE_RADIUS ? node->state.style.radius : theme->radius);
        return tkui_raster_box(
                   surface, &node->state.layout_bounds, parent_background, parent_background, 0) &&
                       tkui_raster_theme_box(surface,
                                             &node->state.layout_bounds,
                                             background,
                                             border,
                                             radius,
                                             app->state.high_contrast ? NULL : theme,
                                             tkui_sdl_app_px(window, 4),
                                             TKUI_RELIEF_RAISED)
                   ? TKUI_SDL_OK
                   : TKUI_SDL_PLATFORM;
    }
    else
    {
        tkui_core_rect line;
        if (!tkui_raster_box(surface, &node->state.layout_bounds, background, background, 0) ||
            !tkui_core_toolbar_separator(&node->state.layout_bounds,
                                         tkui_sdl_app_px(window, 6),
                                         tkui_sdl_app_px(window, 1),
                                         &line))
        {
            return TKUI_SDL_PLATFORM;
        }
        return tkui_raster_box(surface, &line, border, border, 0) ? TKUI_SDL_OK : TKUI_SDL_PLATFORM;
    }
}
#endif

void tkui_sdl_app_toolbar_discard(tkui_widget *node)
{
    if (node->state.kind == TKUI_TOOL_BAR && node->state.first_child)
    {
        tkui_widget *button = node->state.first_child;
#ifdef TACTIK_SDL_APP_TEXT
        tkui_sdl_app_button_destroy(button->button);
#endif
        tkui_free(button->tooltip);
        tkui_free(button);
        node->state.first_child = NULL;
        node->state.last_child = NULL;
        node->state.tool_bar.overflow_button_id = TKUI_WIDGET_ID_NONE;
    }
}

/**
 * @brief Gives the kernel the only state of the SDL child without a tree copy.
 * @param node Borrowing a living child, not NULL.
 * @param context Unused. May be NULL.
 * @return Borrowed state of node; system resources are not affected.
 */
static tkui_widget_state *toolbar_state(tkui_widget *node, void *context)
{
    (void)context;
    return &node->state;
}

/**
 * @brief Checks the general focus limitations of the command without recursively reading the input target.
 * @param node Live immediate child of the panel, not NULL.
 * @param context Not used, NULL is allowed.
 * @return The unit for the placed available button with the TAB policy, otherwise zero.
 */
static int toolbar_available(tkui_widget *node, void *context)
{
    (void)context;
    return !node->state.dead && tkui_core_button_is_kind(node->state.kind) &&
           node->state.layout_placed && (node->state.focus_policy & TKUI_FOCUS_TAB) &&
           tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL) &&
           tkui_core_tree_enabled(&tkui_sdl_app_tree, node);
}

tkui_widget *tkui_sdl_app_toolbar_tab_target(const tkui_widget *node)
{
    return tkui_core_toolbar_tab_target(&node->state, toolbar_state, toolbar_available, NULL);
}

tkui_widget *tkui_sdl_app_toolbar_key_target(tkui_widget *node, const tkui_sdl_event *event)
{
    tkui_toolbar_navigation navigation;
    if (!node->state.parent || node->state.parent->state.kind != TKUI_TOOL_BAR || !event ||
        event->type != TKUI_SDL_EVENT_KEY_DOWN ||
        (event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)))
    {
        return NULL;
    }
    switch (event->key)
    {
        case TKUI_SDL_KEY_HOME:
            navigation = TKUI_TOOLBAR_NAV_HOME;
            break;
        case TKUI_SDL_KEY_END:
            navigation = TKUI_TOOLBAR_NAV_END;
            break;
        case TKUI_SDL_KEY_LEFT:
            navigation = TKUI_TOOLBAR_NAV_PREVIOUS;
            break;
        case TKUI_SDL_KEY_RIGHT:
            navigation = TKUI_TOOLBAR_NAV_NEXT;
            break;
        default:
            return NULL;
    }
    return tkui_core_toolbar_focus_target(
        &node->state.parent->state, node, navigation, toolbar_state, toolbar_available, NULL);
}

/**
 * @brief Reads the width after the general postorder measurement of the SDL tree.
 * @param node Borrowed measured child, not NULL.
 * @param width Required output of physical pixels without changing the node.
 * @param context Unused. May be NULL.
 * @return OK; the validity check is performed by the common kernel.
 */
static tkui_status toolbar_measure(tkui_widget *node, int *width, void *context)
{
    (void)context;
    *width = node->state.desired_w;
    return TKUI_OK;
}

/**
 * @brief Finds the service button by the permanent ID of the immediate child.
 * @param node Borrowed live panel, not NULL.
 * @return Borrowed button or NULL before it is created; foreign/remote IDs are excluded.
 */
static tkui_widget *toolbar_button(const tkui_widget *node)
{
    tkui_widget *child;
    for (child = node->state.first_child; child; child = child->state.next)
    {
        if (!child->state.dead && child->state.id == node->state.tool_bar.overflow_button_id &&
            child->state.tool_bar.internal && tkui_core_button_is_kind(child->state.kind))
        {
            return child;
        }
    }
    return NULL;
}

/**
 * @brief Checks the appearance of the public panel or its regular command after checking the thread.
 * @param node Borrowed handle, NULL is allowed and returns ARGUMENT.
 * @param item A non-zero value requires a regular button of the immediate child of the panel.
 * @return OK or error of stream/handle/type; the result is saved in the application.
 */
static tkui_status toolbar_check(const tkui_widget *node, int item)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)node);
    if (status == TKUI_OK &&
        (item ? !node->state.parent || node->state.parent->state.kind != TKUI_TOOL_BAR ||
                    !tkui_core_button_is_kind(node->state.kind) || node->state.tool_bar.internal
              : node->state.kind != TKUI_TOOL_BAR))
    {
        status = tkui_sdl_app_remember(node->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status;
}

/**
 * @brief Reads the overflow rule of the common panel command.
 * @param item Borrowed live button of the UI thread panel, not NULL.
 * @return The current rule or AS_NEEDED if the validation fails.
 */
tkui_tool_bar_overflow tkui_tool_bar_get_item_overflow(const tkui_widget *item)
{
    return toolbar_check(item, 1) == TKUI_OK ? item->state.tool_bar.overflow
                                             : TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED;
}

/**
 * @brief Reads the number of commands hidden by the last successful layout.
 * @param widget Borrowed live UI thread panel, not NULL.
 * @return The number of commands without separators or zero on error.
 */
int tkui_tool_bar_get_overflow_count(const tkui_widget *widget)
{
    return toolbar_check(widget, 0) == TKUI_OK ? widget->state.tool_bar.overflow_count : 0;
}

/**
 * @brief Finds the service button by the permanent ID of the immediate child.
 * @param widget Borrowed live UI thread panel, not NULL.
 * @return Borrowed button, including hidden button, or NULL on error.
 */
tkui_widget *tkui_tool_bar_get_overflow_button(const tkui_widget *widget)
{
    return toolbar_check(widget, 0) == TKUI_OK ? toolbar_button(widget) : NULL;
}

/**
 * @brief Atomically changes the overflow policy of a normal panel button.
 * @param item Borrowed live button of the UI thread panel, not NULL.
 * @param overflow AS_NEEDED, NEVER or ALWAYS; other values are ignored.
 * @return OK or argument/prepare error; failure saves policy and window frame.
 */
tkui_status tkui_tool_bar_set_item_overflow(tkui_widget *item, tkui_tool_bar_overflow overflow)
{
    tkui_status status = toolbar_check(item, 1);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (overflow < TKUI_TOOL_BAR_OVERFLOW_AS_NEEDED || overflow > TKUI_TOOL_BAR_OVERFLOW_ALWAYS)
    {
        return tkui_sdl_app_remember(item->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (item->state.tool_bar.overflow == overflow)
    {
        return TKUI_OK;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = item->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, item);
        tkui_tool_bar_overflow previous = item->state.tool_bar.overflow;
        tkui_sdl_app_sdk_guard guard;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        item->state.tool_bar.overflow = overflow;
        status = window->state.update_depth ? tkui_sdl_app_layout_window(window)
                                            : tkui_sdl_app_text_relayout_atomic(window);
        if (status != TKUI_OK)
        {
            item->state.tool_bar.overflow = previous;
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
    return tkui_sdl_app_remember(item->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Converts the local panel coordinate to a safe canvas coordinate.
 * @param origin The character coordinate of the panel, including the scroll area.
 * @param offset The non-negative coordinate of the child relative to the panel.
 * @return Sum with saturation up to +/-TKUI_LAYOUT_MAX_EXTENT without overflow int.
 */
static int toolbar_position(int origin, int offset)
{
    int64_t value = (int64_t)origin + offset;
    return value < -TKUI_LAYOUT_MAX_EXTENT  ? -TKUI_LAYOUT_MAX_EXTENT
           : value > TKUI_LAYOUT_MAX_EXTENT ? TKUI_LAYOUT_MAX_EXTENT
                                            : (int)value;
}

/**
 * @brief Selects the padding of the panel based on explicit style and DPI.
 * @param window Borrowed window with finite scale, not NULL.
 * @param node Borrowed panel with checked style, not NULL.
 * @return A non-negative number of physical pixels.
 */
static int toolbar_padding(const tkui_window *window, const tkui_widget *node)
{
    return tkui_sdl_app_px(window,
                           node->state.style.override_mask & TKUI_STYLE_PADDING
                               ? node->state.style.padding
                               : node->state.layout.padding);
}

tkui_status tkui_sdl_app_toolbar_width(const tkui_window *window,
                                       const tkui_widget *node,
                                       int *width)
{
    return tkui_core_toolbar_measure_width(&node->state,
                                           toolbar_button(node),
                                           toolbar_state,
                                           toolbar_measure,
                                           NULL,
                                           tkui_sdl_app_px(window, node->state.layout.gap),
                                           width);
}

void tkui_sdl_app_toolbar_arrange(const tkui_window *window, tkui_widget *node, int vertical)
{
    tkui_widget *child;
    tkui_widget *button = toolbar_button(node);
    tkui_widget_state empty_button;
    int padding = toolbar_padding(window, node);
    int left = node->state.layout_bounds.left;
    int top = node->state.layout_bounds.top;
    if (!vertical)
    {
        /* All visible commands are measured even after the previous overflow. The panel height should not
         * depend on random hidden, and single-line buttons do not move text. */
        for (child = node->state.first_child; child; child = child->state.next)
        {
            child->state.layout_placed =
                !child->state.dead && child->state.visible && child->state.kind != TKUI_MENU_FLYOUT;
            if (child->state.layout_placed)
            {
                child->state.layout_bounds.left = toolbar_position(left, padding);
                child->state.layout_bounds.right =
                    toolbar_position(child->state.layout_bounds.left, child->state.desired_w);
            }
        }
        return;
    }
    /* An empty panel allows the calculation before the factory publishes the service button. */
    tkui_widget_state_init(&empty_button, NULL, NULL, TKUI_BUTTON, TKUI_WIDGET_ID_NONE);
    tkui_core_toolbar_arrange(&node->state,
                              button ? &button->state : &empty_button,
                              toolbar_state,
                              NULL,
                              node->state.layout_bounds.right - left,
                              node->state.layout_bounds.bottom - top,
                              padding,
                              tkui_sdl_app_px(window, node->state.layout.gap));
    for (child = node->state.first_child; child; child = child->state.next)
    {
        if (child->state.layout_placed)
        {
            child->state.layout_bounds.left =
                toolbar_position(left, child->state.layout_bounds.left);
            child->state.layout_bounds.right =
                toolbar_position(left, child->state.layout_bounds.right);
            child->state.layout_bounds.top = toolbar_position(top, child->state.layout_bounds.top);
            child->state.layout_bounds.bottom =
                toolbar_position(top, child->state.layout_bounds.bottom);
        }
    }
}
