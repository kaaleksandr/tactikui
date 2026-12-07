/** @file tkui_sdl_app_motion.c @brief Short transitions through the deadline of a common SDL loop without timers. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_button_internal.h"
#include "tkui_sdl_app_menu_bar_internal.h"
#include "tkui_sdl_app_list_internal.h"
#include "tkui_sdl_app_tree_internal.h"
#include "tkui_sdl_app_breadcrumb_internal.h"
#include "tkui_sdl_app_tab_internal.h"
#include "tkui_sdl_app_calendar_internal.h"
#include "tkui_sdl_app_picker_internal.h"
#include "tkui_sdl_app_progress_internal.h"
#include "tkui_sdl_app_edit_internal.h"
#include "tkui_sdl_app_scroll_internal.h"
#include "tkui_sdl_app_splitter_internal.h"
#include "tkui_sdl_app_chart_internal.h"
#endif

/**
 * @brief Gets the targets of buttons, selections, numeric components, and interactive containers.
 * @param widget Borrowed UI thread node with live app; not NULL, dead allowable before collector.
 * @param hover Required share output is 0/255; hidden/inaccessible hosts get 0.
 * @param pressed Mandatory output of 0/255 share, independent of hover.
 * @return 1 for available supported node, otherwise 0; Label/EditLine do not require these transitions.
 */
static int motion_targets(tkui_widget *widget, int *hover, int *pressed)
{
    int supported =
        tkui_core_button_is_kind(widget->state.kind) || widget->state.kind == TKUI_CHECKBOX ||
        widget->state.kind == TKUI_RADIO_BUTTON || widget->state.kind == TKUI_TOGGLE_SWITCH ||
        widget->state.kind == TKUI_SLIDER || widget->state.kind == TKUI_NUMBER_BOX ||
        widget->state.kind == TKUI_SPLITTER || widget->state.kind == TKUI_RATING_CONTROL ||
        widget->state.kind == TKUI_SCROLL_VIEW || widget->state.kind == TKUI_CHART;
    int available = supported && !widget->state.dead &&
                    tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL) &&
                    tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) &&
                    (widget->state.kind != TKUI_RATING_CONTROL || !widget->rating.read_only);
    *hover = available && widget->state.hover ? 255 : 0;
    *pressed = available && widget->state.pressed ? 255 : 0;
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->chart)
    {
        tkui_sdl_app_chart *chart = widget->chart;
        size_t first = chart->visible.first;
        int pinned =
            available && chart->pinned > first && chart->pinned <= first + chart->visible.count;
        size_t active = pinned ? chart->pinned : *hover ? chart->hover : 0;
        if (active || !available)
        {
            chart->guide_category = active;
        }
        *hover = active ? 255 : 0;
        *pressed = pinned ? 255 : 0;
    }
#endif
    return available;
}

/**
 * @brief Collects hover/press, toggle, or four channels of a component/band.
 * @param widget Borrowed node of UI thread; not NULL, dead permitted before collector.
 * @param channels A mandatory output of the array with a capacity of four borrowed channels.
 * @param targets Mandatory four-part output 0/255; first counts are used.
 * @param available Optional output of the accessibility of the supported view; NULL skips the record.
 * @return Number of channels 2/3/4; hidden/disabled nodes remove hover/press, toggle saves selection.
 */
static int motion_channels(tkui_widget *widget,
                           tkui_motion_channel **channels,
                           int *targets,
                           int *available)
{
    int enabled = motion_targets(widget, &targets[0], &targets[1]);
    if (available)
    {
        *available = enabled;
    }
    channels[0] = &widget->state.hover_motion;
    channels[1] = &widget->state.press_motion;
    if (widget->state.kind == TKUI_SCROLL_VIEW)
    {
        int part;
        for (part = 0; part < 2; ++part)
        {
            channels[part * 2] = &widget->state.button_hover_motion[part];
            channels[part * 2 + 1] = &widget->state.button_press_motion[part];
            targets[part * 2] =
                enabled && widget->state.hover && widget->scroll.hover_axis == part + 1 ? 255 : 0;
            targets[part * 2 + 1] =
                enabled && widget->state.pressed && widget->scroll.pressed_axis == part + 1 ? 255
                                                                                            : 0;
        }
        return 4;
    }
    if (widget->state.kind == TKUI_TOGGLE_SWITCH)
    {
        channels[2] = &widget->state.toggle_motion;
        targets[2] = widget->state.checked ? 255 : 0;
        return 3;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.kind == TKUI_NUMBER_BOX && widget->edit)
    {
        int part;
        for (part = 0; part < 2; ++part)
        {
            int active = enabled && !tkui_edit_model_is_read_only(widget->edit->model) &&
                         widget->state.number.spin_placement != TKUI_NUMBER_SPIN_HIDDEN &&
                         (widget->state.number.spin_placement == TKUI_NUMBER_SPIN_COMPACT ||
                          tkui_core_number_can_step(&widget->state.number, part ? 1 : -1));
            channels[part * 2] = &widget->state.button_hover_motion[part];
            channels[part * 2 + 1] = &widget->state.button_press_motion[part];
            targets[part * 2] =
                active && widget->state.hover && widget->state.number.hover_part == part ? 255 : 0;
            targets[part * 2 + 1] =
                active && widget->state.pressed && widget->state.number.pressed_part == part ? 255
                                                                                             : 0;
        }
        return 4;
    }
    if (widget->button &&
        (widget->state.kind == TKUI_SPLIT_BUTTON || widget->state.kind == TKUI_TOGGLE_SPLIT_BUTTON))
    {
        channels[2] = &widget->button->menu_hover_motion;
        channels[3] = &widget->button->menu_press_motion;
        targets[2] = widget->button->hover_part ? targets[0] : 0;
        targets[3] = widget->button->pressed_part ? targets[1] : 0;
        if (widget->button->hover_part)
        {
            targets[0] = 0;
        }
        if (widget->button->pressed_part)
        {
            targets[1] = 0;
        }
        return 4;
    }
#endif
    return 2;
}

/**
 * @brief Immediately sets a ready target, including the case of the previous active transition target.
 * @param channel Borrowed modifiable channel; not NULL.
 * @param target The verified share is 0 or 255.
 * @return Returns nothing; the channel no longer requires frames.
 */
static void motion_snap(tkui_motion_channel *channel, int target)
{
    channel->from = target;
    channel->target = target;
    channel->duration = 0;
}

/**
 * @brief Match targets to input, continuing transitions from the current share of the common core channel.
 * @param widget Borrowed UI thread node with live app; not NULL, dead allowed before collector.
 * @param now Monotonic milliseconds modulo 2^32.
 * @return 1 if frames are needed, otherwise 0; memory and system timers are not allocated.
 */
int tkui_sdl_app_motion_update(tkui_widget *widget, uint32_t now)
{
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.kind == TKUI_SCROLL_VIEW)
    {
        /* Scrolling and resize changes the hover bars even without a new pointer movement. */
        tkui_sdl_app_scroll_update_hover(widget);
    }
    if (widget->list)
    {
        return tkui_sdl_app_list_motion(widget, now, NULL, 0);
    }
    if (widget->breadcrumb)
    {
        return tkui_sdl_app_breadcrumb_motion(widget, now, NULL, 0);
    }
    if (widget->picker)
    {
        return tkui_sdl_app_picker_motion(widget, now, NULL, 0);
    }
    if (widget->calendar)
    {
        return tkui_sdl_app_calendar_motion(widget, now, NULL, 0);
    }
    if (widget->tab)
    {
        return tkui_sdl_app_tab_motion(widget, now, NULL, 0);
    }
    if (widget->tree)
    {
        return tkui_sdl_app_tree_motion(widget, now, NULL, 0);
    }
    if (widget->menu_bar)
    {
        return tkui_sdl_app_menu_bar_motion(widget, now, NULL, 0);
    }
#endif
    tkui_motion_channel *channels[4];
    int targets[4], index, available, active = 0;
    int count = motion_channels(widget, channels, targets, &available);
    int snap = !widget->state.app->state.animate_controls ||
               widget->state.app->state.high_contrast || !available;
    for (index = 0; index < count; ++index)
    {
        if (snap)
        {
            motion_snap(channels[index], targets[index]);
        }
        else
        {
            active |= tkui_motion_retarget(channels[index],
                                           targets[index],
                                           widget->state.kind == TKUI_TOGGLE_SWITCH && index == 2
                                               ? TKUI_TOGGLE_DURATION_MS
                                           : index % 2 ? TKUI_PRESS_DURATION_MS
                                                       : TKUI_HOVER_DURATION_MS,
                                           now);
        }
    }
    return active;
}

/**
 * @brief Removes subtree transitions when system policy changes or shutdowns without recursion.
 * @param root Borrowed UI thread root before collector; not NULL, app remains alive.
 * @return Returns nothing; input flags are not changed, channels immediately show current targets.
 */
void tkui_sdl_app_motion_reset(tkui_widget *root)
{
    tkui_widget *node;
    for (node = root; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, root))
    {
#ifdef TACTIK_SDL_APP_TEXT
        if (node->state.kind == TKUI_SCROLL_VIEW)
        {
            tkui_sdl_app_scroll_update_hover(node);
            /* Place the descendants on the next frame only when jumping to the final position. */
            if (node->scroll.visual_x != node->scroll.x || node->scroll.visual_y != node->scroll.y)
            {
                node->scroll.dirty = 1;
            }
            node->scroll.visual_x = node->scroll.x;
            node->scroll.visual_y = node->scroll.y;
            node->scroll.motion_x.from = node->scroll.motion_x.target = node->scroll.x;
            node->scroll.motion_y.from = node->scroll.motion_y.target = node->scroll.y;
            node->scroll.motion_x.duration = node->scroll.motion_y.duration = 0;
            node->scroll.drag_axis = 0;
            node->scroll.pressed_axis = 0;
            node->scroll.wheel_x = node->scroll.wheel_y = 0;
        }
        if (node->list)
        {
            tkui_sdl_app_list_motion(node, 0, NULL, 1);
            continue;
        }
        if (node->breadcrumb)
        {
            tkui_sdl_app_breadcrumb_motion(node, 0, NULL, 1);
            continue;
        }
        if (node->picker)
        {
            tkui_sdl_app_picker_motion(node, 0, NULL, 1);
            continue;
        }
        if (node->calendar)
        {
            tkui_sdl_app_calendar_motion(node, 0, NULL, 1);
            continue;
        }
        if (node->tab)
        {
            tkui_sdl_app_tab_motion(node, 0, NULL, 1);
            continue;
        }
        if (node->tree)
        {
            tkui_sdl_app_tree_motion(node, 0, NULL, 1);
            continue;
        }
        if (node->menu_bar)
        {
            tkui_sdl_app_menu_bar_motion(node, 0, NULL, 1);
            continue;
        }
        if (node->state.kind == TKUI_GIF_ANIMATION)
        {
            tkui_sdl_app_gif_frame(node, tkui_sdl_ticks(), NULL, 1);
            continue;
        }
        if (node->progress || node->state.kind == TKUI_PROGRESS_SPINNER)
        {
            tkui_sdl_app_progress_frame(node, tkui_sdl_ticks(), NULL, 1);
            continue;
        }
#endif
        tkui_motion_channel *channels[4];
        int targets[4], index;
        int count = motion_channels(node, channels, targets, NULL);
        for (index = 0; index < count; ++index)
        {
            motion_snap(channels[index], targets[index]);
        }
    }
}

/**
 * @brief Updates window transitions and redraws the changing area of the active component.
 * @param window Borrowed live window from the UI thread canvas; not NULL, hidden is allowed.
 * @param now Monotonic SDL milliseconds without truncation for absolute time.
 * @param deadline Minimum absolute timeout or NULL for synchronous update without waiting.
 * @return OK or invalidate error; completion of transition also requests the last frame.
 */
tkui_status tkui_sdl_app_motion_frame(tkui_window *window, uint64_t now, uint64_t *deadline)
{
    tkui_widget *node;
    for (node = window; node;
         node = (tkui_widget *)tkui_core_tree_next(&tkui_sdl_app_tree, node, window))
    {
#ifdef TACTIK_SDL_APP_TEXT
        if (node->list)
        {
            tkui_sdl_app_list_motion(node, now, deadline, 0);
            continue;
        }
        if (node->breadcrumb)
        {
            tkui_sdl_app_breadcrumb_motion(node, now, deadline, 0);
            continue;
        }
        if (node->picker)
        {
            tkui_sdl_app_picker_motion(node, now, deadline, 0);
            continue;
        }
        if (node->calendar)
        {
            tkui_sdl_app_calendar_motion(node, now, deadline, 0);
            continue;
        }
        if (node->tab)
        {
            tkui_sdl_app_tab_motion(node, now, deadline, 0);
            continue;
        }
        if (node->tree)
        {
            tkui_sdl_app_tree_motion(node, now, deadline, 0);
            continue;
        }
        if (node->menu_bar)
        {
            tkui_sdl_app_menu_bar_motion(node, now, deadline, 0);
            continue;
        }
        if (node->state.kind == TKUI_GIF_ANIMATION)
        {
            tkui_sdl_app_gif_frame(node, now, deadline, 0);
            continue;
        }
        if (node->progress || node->state.kind == TKUI_PROGRESS_SPINNER)
        {
            tkui_sdl_app_progress_frame(node, now, deadline, 0);
            continue;
        }
#endif
        tkui_motion_channel *channels[4];
        int targets[4], index, was_active = 0, active;
        int count = motion_channels(node, channels, targets, NULL);
        for (index = 0; index < count; ++index)
        {
            was_active |= channels[index]->duration != 0;
        }
        active = tkui_sdl_app_motion_update(node, (uint32_t)now);
        if (active || was_active)
        {
            tkui_sdl_status status;
#ifdef TACTIK_SDL_APP_TEXT
            if (node->state.kind == TKUI_SPLITTER)
            {
                status = tkui_sdl_app_splitter_invalidate_handle(node, window);
            }
            else
#endif
            {
                status = tkui_sdl_canvas_invalidate(window->canvas, &node->state.layout_bounds);
            }
            if (status != TKUI_SDL_OK)
            {
                switch (status)
                {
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
        }
        if (active && deadline)
        {
            uint32_t remaining = 15;
            for (index = 0; index < count; ++index)
            {
                const tkui_motion_channel *channel = channels[index];
                if (channel->duration)
                {
                    uint32_t rest = channel->duration - ((uint32_t)now - channel->started);
                    if (rest < remaining)
                    {
                        remaining = rest;
                    }
                }
            }
            /* There are no separate SDL timers; saturating adding saves the sentinel waiting. */
            {
                uint64_t next = now > UINT64_MAX - remaining ? UINT64_MAX : now + remaining;
                if (next < *deadline)
                {
                    *deadline = next;
                }
            }
        }
    }
    return TKUI_OK;
}
