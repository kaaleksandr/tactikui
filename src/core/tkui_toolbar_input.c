/** @file tkui_toolbar_input.c @brief Selecting the focus targets of the panel without window resources. */
#include "tkui_toolbar_input.h"

tkui_widget *tkui_core_toolbar_tab_target(const tkui_widget_state *toolbar,
                                          tkui_toolbar_state_fn state,
                                          tkui_toolbar_available_fn available,
                                          void *context)
{
    tkui_widget *child, *first = NULL;
    if (!toolbar || toolbar->kind != TKUI_TOOL_BAR || !state || !available)
    {
        return NULL;
    }
    for (child = toolbar->first_child; child; child = state(child, context)->next)
    {
        if (available(child, context))
        {
            if (state(child, context)->id == toolbar->tool_bar.focus_id)
            {
                return child;
            }
            if (!first || state(first, context)->tool_bar.internal)
            {
                first = child;
            }
        }
    }
    return first;
}

tkui_widget *tkui_core_toolbar_focus_target(const tkui_widget_state *toolbar,
                                            tkui_widget *current,
                                            tkui_toolbar_navigation navigation,
                                            tkui_toolbar_state_fn state,
                                            tkui_toolbar_available_fn available,
                                            void *context)
{
    tkui_widget *child, *first = NULL, *last = NULL, *previous = NULL, *next = NULL;
    tkui_widget *overflow = NULL;
    int found = 0;
    if (!toolbar || toolbar->kind != TKUI_TOOL_BAR || !state || !available ||
        navigation < TKUI_TOOLBAR_NAV_HOME || navigation > TKUI_TOOLBAR_NAV_NEXT)
    {
        return NULL;
    }
    for (child = toolbar->first_child; child; child = state(child, context)->next)
    {
        /* The slave child is created first, but always visually completes the panel. */
        if (state(child, context)->id == toolbar->tool_bar.overflow_button_id)
        {
            overflow = child;
            continue;
        }
        if (!available(child, context))
        {
            continue;
        }
        if (!first)
        {
            first = child;
        }
        if (found && !next)
        {
            next = child;
        }
        if (child == current)
        {
            previous = last;
            found = 1;
        }
        last = child;
    }
    if (overflow && available(overflow, context))
    {
        if (!first)
        {
            first = overflow;
        }
        if (current == overflow)
        {
            previous = last;
        }
        else if (found && !next)
        {
            next = overflow;
        }
        last = overflow;
    }
    if (navigation == TKUI_TOOLBAR_NAV_HOME)
    {
        return first;
    }
    if (navigation == TKUI_TOOLBAR_NAV_END)
    {
        return last;
    }
    return navigation == TKUI_TOOLBAR_NAV_PREVIOUS ? (previous ? previous : last)
                                                   : (next ? next : first);
}
