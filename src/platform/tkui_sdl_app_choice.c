/** @file tkui_sdl_app_choice.c @brief Public notes and SDL radio groups on the common model. */
#include "tkui_sdl_app_internal.h"

/**
 * @brief Reads a single embedded state without callbacks and tree changes.
 * @param node Borrowed live or held to collector node; not NULL.
 * @param context Unused. May be NULL.
 * @return Borrowed state of the node; ownership does not change.
 */
static tkui_widget_state *choice_state(void *node, void *context)
{
    (void)context;
    return &((tkui_widget *)node)->state;
}

/**
 * @brief Adds the actual location and window belonging to the common radio group rules.
 * @param candidate Borrowed live candidate Radio; not NULL.
 * @param origin Borrowed live source Radio; not NULL.
 * @param context Unused. May be NULL.
 * @return 1 for the placed node of the same logical window, otherwise 0.
 */
static int choice_eligible(void *candidate, void *origin, void *context)
{
    tkui_widget *widget = (tkui_widget *)candidate;
    (void)context;
    return widget->state.layout_placed && tkui_core_tree_root(&tkui_sdl_app_tree, candidate) ==
                                              tkui_core_tree_root(&tkui_sdl_app_tree, origin);
}

/**
 * @brief Marks a drawing of a mark that has already been modified without events and system pump.
 * @param node Borrowed UI thread node; not NULL.
 * @param context Unused. May be NULL.
 * @return Returns nothing; the other members of the radio group are updated by the same callback.
 */
static void choice_changed(void *node, void *context)
{
    tkui_widget *widget = (tkui_widget *)node;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    (void)context;
    if (window && window->canvas)
    {
        tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
    }
}

/** @brief The adapter does not own the tree; the memory and lifetime is held by the SDL application. */
const tkui_core_choice tkui_sdl_app_choice = {
    &tkui_sdl_app_tree, choice_state, choice_eligible, choice_changed, NULL
};

/**
 * @brief Checks the stream and the component type before reading the selection parameters.
 * @param widget Borrowed live handle of UI thread or NULL.
 * @param kind Required Checkbox/Radio.
 * @return OK or ARGUMENT/THREAD; error is saved in the available app.
 */
static tkui_status choice_check(const tkui_widget *widget, tkui_widget_kind kind)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status == TKUI_OK && widget->state.kind != kind)
    {
        status = tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return status == TKUI_OK ? tkui_sdl_app_remember(widget->state.app, TKUI_OK) : status;
}

/**
 * @brief Enables the third step Checkbox; prohibition unchecks the partial checkbox without CHANGE.
 * @param widget Live Checkbox UI thread; not NULL.
 * @param enabled A non-zero value allows INDETERMINATE, zero forbids.
 * @return OK or check error; layout/font and handlers are not changed.
 */
tkui_status tkui_checkbox_set_three_state(tkui_widget *widget, int enabled)
{
    tkui_status status = choice_check(widget, TKUI_CHECKBOX);
    if (status == TKUI_OK)
    {
        tkui_core_choice_set_three_state(&widget->state, enabled);
        choice_changed(widget, NULL);
    }
    return status;
}

/**
 * @brief Reads the partial mark resolution without allocations.
 * @param widget Live Checkbox UI thread or NULL to check for errors.
 * @return 1 if third state is allowed, otherwise 0, including error.
 */
int tkui_checkbox_get_three_state(const tkui_widget *widget)
{
    return choice_check(widget, TKUI_CHECKBOX) == TKUI_OK ? widget->state.choice_three_state : 0;
}

/**
 * @brief It silently assigns the full state of the Checkbox to the general model.
 * @param widget Live Checkbox UI thread; not NULL.
 * @param state UNCHECKED/CHECKED or INDETERMINATE for three_state; other values are forbidden.
 * @return OK or ARGUMENT/THREAD; canceling keeps the previous check mark, no events.
 */
tkui_status tkui_checkbox_set_state(tkui_widget *widget, tkui_check_state state)
{
    tkui_status status = choice_check(widget, TKUI_CHECKBOX);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!tkui_core_choice_set_state(&widget->state, state))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    choice_changed(widget, NULL);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads the full state of the Checkbox without allocations.
 * @param widget Live Checkbox UI thread or NULL to check for errors.
 * @return UNCHECKED/CHECKED/INDETERMINATE or UNCHECKED if error.
 */
tkui_check_state tkui_checkbox_get_state(const tkui_widget *widget)
{
    return choice_check(widget, TKUI_CHECKBOX) == TKUI_OK ? (tkui_check_state)widget->state.checked
                                                          : TKUI_UNCHECKED;
}

/**
 * @brief Appoints an independent radio group and silently withdraws its previous choice in conflict.
 * @param widget Live Radio UI thread; not NULL.
 * @param group_id 0 for children of one parent, positive ID for group of whole window.
 * @return OK or ARGUMENT/THREAD; negative ID keeps the previous group and checks.
 */
tkui_status tkui_radio_button_set_group(tkui_widget *widget, int group_id)
{
    tkui_status status = choice_check(widget, TKUI_RADIO_BUTTON);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (group_id < 0)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.radio_group_id = group_id;
    if (widget->state.checked)
    {
        tkui_core_choice_set_checked(&tkui_sdl_app_choice, widget, 1);
    }
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads the radio group ID without bypassing the tree.
 * @param widget Live Radio UI thread or NULL to check for errors.
 * @return A non-negative ID or 0 on error; zero also indicates the parent group.
 */
int tkui_radio_button_get_group(const tkui_widget *widget)
{
    return choice_check(widget, TKUI_RADIO_BUTTON) == TKUI_OK ? widget->state.radio_group_id : 0;
}
