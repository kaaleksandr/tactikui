/** @file tkui_sdl_app_combo.c @brief Public items and SDL ComboBox selection on common models. */
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_combo_panel.h"
#endif
#include "../core/tkui_unicode_internal.h"
#include "tkui_sdl_app_combo_internal.h"
#include <tactik/core/tkui_combo_edit.h>
#include <tactik/tkui_utf8.h>
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <string.h>
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_edit_internal.h"
#endif

/**
 * @brief Checks the stream, lifetime, and list type.
 * @param widget Borrowed handle or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; the error is saved in the application.
 */
static tkui_status combo_check(const tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(
        widget->state.app, widget->state.kind == TKUI_COMBO_BOX ? TKUI_OK : TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Changes the model under lifetime/SDK guard and delivers CHANGE after publication.
 * @param widget A valid live ComboBox, not NULL.
 * @param operation 0=select, 1=insert, 2=remove, 3=set text, 4=clear, 5=free text, 6=submit.
 * @param index Index according to operation; for clear/free text/submit ignored.
 * @param text Borrowed UTF-8 for insert/set text/free text/submit; otherwise NULL.
 * @param data Borrowing data for insert; otherwise NULL.
 * @return OK or error; model error is atomic, view error leaves model for retraining.
 */
static tkui_status combo_apply(
    tkui_widget *widget, int operation, int index, const char *text, void *data)
{
#ifdef TACTIK_SDL_APP_TEXT
    tkui_app *app = widget->state.app;
    tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
    tkui_combo_state *state = &widget->state.combo;
    int previous = state->index, changed = 0;
    unsigned revision = state->edit_revision;
    uint64_t items_revision = widget->combo_items.revision;
    tkui_status status;
    tkui_sdl_app_sdk_guard guard;
    tkui_sdl_app_dispatch_begin(app);
    guard = tkui_sdl_app_sdk_enter(app);
    if (operation == 0)
    {
        status =
            tkui_core_combo_edit_select(state, &widget->combo_items, widget->edit->model, index);
    }
    else if (operation == 1)
    {
        status = tkui_core_combo_edit_insert(
            state, &widget->combo_items, widget->edit->model, index, text, data);
    }
    else if (operation == 2)
    {
        status =
            tkui_core_combo_edit_remove(state, &widget->combo_items, widget->edit->model, index);
    }
    else if (operation == 3)
    {
        status = tkui_core_combo_edit_set_text(
            state, &widget->combo_items, widget->edit->model, index, text);
    }
    else if (operation == 5 || operation == 6)
    {
        status = tkui_core_combo_edit_submit_saved(state,
                                                   &widget->combo_items,
                                                   widget->edit->model,
                                                   text,
                                                   operation == 5 ? TKUI_COMBO_INSERT_NONE
                                                                  : state->insert_policy,
                                                   &widget->edit->combo_committed);
    }
    else
    {
        status = tkui_core_combo_edit_select(state, &widget->combo_items, widget->edit->model, -1);
        if (status == TKUI_OK)
        {
            tkui_core_combo_model_dispose(&widget->combo_items);
        }
    }
    if (status == TKUI_OK)
    {
        changed = operation == 0
                      ? state->edit_revision != revision
                      : previous != state->index || (operation == 2 && previous == index);
        if (operation == 6 && items_revision != widget->combo_items.revision)
        {
            changed = 1;
        }
        if (operation < 5 && (state->index >= 0 || operation == 0 || operation == 4 ||
                              (operation == 2 && previous >= 0)))
        {
            tkui_free(widget->edit->combo_committed);
            widget->edit->combo_committed = NULL;
        }
        widget->state.edit.pending = 0;
        if (app->combo_active == widget && (operation != 0 || state->edit_revision != revision))
        {
            status = tkui_sdl_app_combo_popup_cancel(app);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_edit_control_refresh(widget->edit->control);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_layout_window(window);
        }
        tkui_sdl_canvas_invalidate(window->canvas, NULL);
    }
    tkui_sdl_app_sdk_leave(app, guard);
    if (changed)
    {
        tkui_sdl_app_value_event(widget, TKUI_CHANGE, state->index);
    }
    return tkui_sdl_app_dispatch_end(app, status);
#else
    (void)operation;
    (void)index;
    (void)text;
    (void)data;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Inserts a UTF-8 copy of the caption with the first paragraph automatically selected.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param index Position with limit 0..count.
 * @param text Strict UTF-8, not NULL; is being copied.
 * @param data Borrowing data is either NULL.
 * @return OK or error; callback CHANGE can close the owner.
 */
tkui_status tkui_combo_box_insert_item_utf8(tkui_widget *widget,
                                            int index,
                                            const char *text,
                                            void *data)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!text)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return combo_apply(widget, 1, index, text, data);
}

/**
 * @brief Adds an item to the end of the list.
 * @param widget A live ComboBox, not NULL.
 * @param text The copyable string is strict UTF-8, not NULL.
 * @param data Borrowing data is either NULL.
 * @return OK or error; ownership of data is not transferred.
 */
tkui_status tkui_combo_box_add_item_utf8(tkui_widget *widget, const char *text, void *data)
{
    return tkui_combo_box_insert_item_utf8(widget, INT_MAX, text, data);
}

/**
 * @brief Replaces the caption and text of the selected value atomically at the model level.
 * @param widget A live ComboBox, not NULL.
 * @param index Existing item index.
 * @param text Strict UTF-8, not NULL; is being copied.
 * @return OK or error; order and data are saved.
 */
tkui_status tkui_combo_box_set_item_text_utf8(tkui_widget *widget, int index, const char *text)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!text)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return combo_apply(widget, 3, index, text, NULL);
}

/**
 * @brief Reads the caption without converting the internal UTF-8.
 * @param widget A live ComboBox, not NULL.
 * @param index Existing item index.
 * @param buffer Output either NULL for size request; small buffer is not changed.
 * @param capacity Capacity in bytes with zero.
 * @return Required bytes with zero or 0 on error.
 */
size_t tkui_combo_box_get_item_text_utf8(const tkui_widget *widget,
                                         int index,
                                         char *buffer,
                                         size_t capacity)
{
    const char *text;
    size_t required;
    if (combo_check(widget) != TKUI_OK)
    {
        return 0;
    }
    if (index < 0 || index >= widget->combo_items.count)
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return 0;
    }
    text = widget->combo_items.items[index].text;
    required = strlen(text) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, text, required);
    }
    return required;
}

/**
 * @brief Finds the first exact case-sensitive match.
 * @param widget A live ComboBox, not NULL.
 * @param text Strict UTF-8 with zero, not NULL; borrowed.
 * @return Index either -1; no match leaves OK, wrong UTF-8 — ARGUMENT.
 */
int tkui_combo_box_find_text_utf8(const tkui_widget *widget, const char *text)
{
    int index;
    if (combo_check(widget) != TKUI_OK)
    {
        return -1;
    }
    if (!text || !tkui_utf8_validate(text))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return -1;
    }
    for (index = 0; index < widget->combo_items.count; ++index)
    {
        if (!strcmp(widget->combo_items.items[index].text, text))
        {
            return index;
        }
    }
    return -1;
}

/**
 * @brief Assigns the selected item by full caption without free entry.
 * @param widget A checked ComboBox, not NULL.
 * @param text Verified UTF-8, not NULL.
 * @return OK or error; only readonly mode rejects the missing caption.
 */
tkui_status tkui_sdl_app_combo_text(tkui_widget *widget, const char *text)
{
    int index;
    if (widget->state.combo.editable)
    {
        return combo_apply(widget, 5, 0, text, NULL);
    }
    index = tkui_combo_box_find_text_utf8(widget, text);
    return index >= 0 ? tkui_combo_box_set_current_index(widget, index)
                      : tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
}

/**
 * @brief Selects an existing index or -1 to deselect.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param index Index according to the operation; unacceptable value rejected.
 * @return OK or error; CHANGE is delivered after the state is published.
 */
tkui_status tkui_combo_box_set_current_index(tkui_widget *widget, int index)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return combo_apply(widget, 0, index, NULL, NULL);
}

/**
 * @brief Removes the existing item and retains the agreed selection.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param index Index according to the operation; unacceptable value rejected.
 * @return OK or error; CHANGE is delivered after the state is published.
 */
tkui_status tkui_combo_box_remove_item(tkui_widget *widget, int index)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return combo_apply(widget, 2, index, NULL, NULL);
}

/**
 * @brief Clears items and selected text, freeing up its own lines.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return OK or error; CHANGE is delivered after the state is published.
 */
tkui_status tkui_combo_box_clear(tkui_widget *widget)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return combo_apply(widget, 4, 0, NULL, NULL);
}

/**
 * @brief Reads the current ComboBox property without allocating memory.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return The value of the property or 0 on error.
 */
int tkui_combo_box_count(const tkui_widget *widget)
{
    return combo_check(widget) == TKUI_OK ? widget->combo_items.count : 0;
}

/**
 * @brief Reads the current ComboBox property without allocating memory.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return The value of the property or -1 on error.
 */
int tkui_combo_box_get_current_index(const tkui_widget *widget)
{
    return combo_check(widget) == TKUI_OK ? widget->state.combo.index : -1;
}

/**
 * @brief Reads the current ComboBox property without allocating memory.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return The value of the property or 0 on error.
 */
int tkui_combo_box_get_editable(const tkui_widget *widget)
{
    return combo_check(widget) == TKUI_OK ? widget->state.combo.editable : 0;
}

/**
 * @brief Reads the current ComboBox property without allocating memory.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return The value of the property or 0 on error.
 */
int tkui_combo_box_get_max_visible_items(const tkui_widget *widget)
{
    return combo_check(widget) == TKUI_OK ? widget->state.combo.max_visible_items : 0;
}

/**
 * @brief Reads the non-proprietary binding of the item.
 * @param widget A live ComboBox, not NULL.
 * @param index Existing index.
 * @return Borrowing data or NULL if missing/error.
 */
void *tkui_combo_box_get_item_data(const tkui_widget *widget, int index)
{
    if (!tkui_combo_box_get_item_text_utf8(widget, index, NULL, 0))
    {
        return NULL;
    }
    return widget->combo_items.items[index].data;
}

/**
 * @brief Replaces the missing data without changing the selection and events.
 * @param widget A live ComboBox, not NULL.
 * @param index Existing index.
 * @param data Borrowed pointer or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; the previous data is not released.
 */
tkui_status tkui_combo_box_set_item_data(tkui_widget *widget, int index, void *data)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return tkui_sdl_app_remember(widget->state.app,
                                 tkui_core_combo_model_set_data(&widget->combo_items, index, data));
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Searches the entire commit string and publishes only the final result.
 * @param widget Live ComboBox under external dispatch guard, not NULL.
 * @param text Borrowed UTF-8 or NULL; incorrect UTF-8 is rejected until the search is changed.
 * @return OK or error; callbacks can close the widget, after them the state is not read.
 */
tkui_status tkui_sdl_app_combo_search(tkui_widget *widget, const char *text)
{
    tkui_app *app = widget->state.app;
    int current, original;
    size_t remaining;
    uint64_t now = tkui_sdl_ticks();
    widget->edit->combo_composing = 0;
    if (!widget->state.combo.text_search_enabled || !text || !*text)
    {
        return TKUI_OK;
    }
    if (!tkui_utf8_validate(text))
    {
        return TKUI_ERROR_FORMAT;
    }
    current =
        app->combo_active == widget ? app->combo_popup->view->selected : widget->state.combo.index;
    original = current;
    remaining = strlen(text);
    while (remaining)
    {
        uint32_t scalar;
        size_t bytes = tkui_utf8_decode_scalar((const unsigned char *)text, remaining, &scalar);
        int found = tkui_core_combo_search_character(
            &widget->edit->combo_search, &widget->combo_items, current, scalar, now);
        if (found >= 0)
        {
            current = found;
        }
        text += bytes;
        remaining -= bytes;
    }
    if (current == original)
    {
        return TKUI_OK;
    }
    return app->combo_active == widget ? tkui_sdl_combo_panel_choose(app->combo_popup, current)
                                       : tkui_sdl_app_combo_accept(widget, current);
}

/**
 * @brief Publishes the user's choice and reports ACTIVATE after CHANGE.
 * @param widget Live ComboBox under external dispatch guard, not NULL.
 * @param index Verified model index.
 * @return OK or error; closed from CHANGE component does not get ACTIVATE.
 */
tkui_status tkui_sdl_app_combo_accept(tkui_widget *widget, int index)
{
    tkui_status status = combo_apply(widget, 0, index, NULL, NULL);
    if (status == TKUI_OK && !widget->state.dead)
    {
        tkui_sdl_app_value_event(widget, TKUI_ACTIVATE, index);
    }
    return status;
}

/**
 * @brief Checks that the selection still belongs to the automatically added tail.
 * @param edit Live editor set, not NULL.
 * @return Non-zero value with fixed text and highlighting; no allocations.
 */
static int completion_selected(tkui_sdl_app_edit *edit)
{
    size_t anchor, caret;
    tkui_edit_model_selection(edit->model, &anchor, &caret);
    return edit->combo_completion_end &&
           edit->combo_completion_revision == tkui_edit_model_revision(edit->model) &&
           anchor == edit->combo_completion_start && caret == edit->combo_completion_end;
}

/**
 * @brief Provides input and only completes the completed plain TEXT after model change.
 * @param widget Live editable ComboBox under dispatch guard, not NULL.
 * @param event Borrowed snapshot, not NULL.
 * @param actions Required output flags controller.
 * @return Controller/refresh error or OK; failure to complete saves the text already typed.
 */
tkui_status tkui_sdl_app_combo_edit_input(tkui_widget *widget,
                                          const tkui_sdl_event *event,
                                          unsigned *actions)
{
    tkui_sdl_app_edit *edit = widget->edit;
    uint64_t revision = tkui_edit_model_revision(edit->model);
    int start, length, candidate;
    const char *preedit =
        tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(edit->control), &start, &length);
    int composing = *preedit || edit->combo_composing;
    tkui_status status;
    if (event->type == TKUI_SDL_EVENT_COMPOSITION && event->text && *event->text)
    {
        edit->combo_composing = 1;
    }
    if (event->type == TKUI_SDL_EVENT_KEY_DOWN && !*preedit)
    {
        /* After the cancelled composition, the new physical key starts normal input. */
        edit->combo_composing = 0;
    }
    if (event->type == TKUI_SDL_EVENT_KEY_DOWN && event->key == TKUI_SDL_KEY_ESCAPE && !*preedit &&
        completion_selected(edit))
    {
        status = tkui_edit_model_insert(edit->model, "");
        if (status == TKUI_OK)
        {
            edit->combo_completion_end = 0;
            *actions = TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION | TKUI_SDL_EDIT_HANDLED;
            status = tkui_sdl_edit_control_refresh(edit->control);
        }
        return status;
    }
    status = tkui_sdl_edit_control_handle(edit->control, event, actions);
    if (event->type == TKUI_SDL_EVENT_TEXT)
    {
        edit->combo_composing = 0;
        if (status == TKUI_OK && !composing &&
            widget->state.combo.completion == TKUI_COMBO_COMPLETION_INLINE &&
            tkui_edit_model_revision(edit->model) != revision)
        {
            tkui_status completed =
                tkui_core_combo_edit_complete(&widget->combo_items, edit->model, &candidate);
            if (completed != TKUI_OK)
            {
                /* Do not cancel delivered text when there is not enough memory for the hint. */
                tkui_sdl_app_remember(widget->state.app, completed);
            }
            else if (candidate >= 0)
            {
                tkui_edit_model_selection(
                    edit->model, &edit->combo_completion_start, &edit->combo_completion_end);
                edit->combo_completion_revision = tkui_edit_model_revision(edit->model);
                *actions |= TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION;
                status = tkui_sdl_edit_control_refresh(edit->control);
            }
        }
    }
    return status;
}

/**
 * @brief Separates arrow and ComboBox text input, handles keys, wheel, search and focus.
 * @param widget Live ComboBox under router dispatch guard, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed event with coordinates in SDL units or NULL outside EVENT.
 * @param window Live window owner, not NULL.
 * @return 1 for absorbed input, 0 for router, -1 passes input to the general editor.
 */
int tkui_sdl_app_combo_notify(tkui_widget *widget,
                              tkui_sdl_input_notice notice,
                              const tkui_sdl_event *event,
                              tkui_window *window)
{
    int index = widget->state.combo.index, handled = 0;
    if (widget->state.combo.editable)
    {
        if (notice == TKUI_SDL_INPUT_ACTIVATE)
        {
            if (widget->edit->combo_arrow_pressed)
            {
                widget->edit->combo_arrow_pressed = 0;
                window->input_status = tkui_sdl_app_combo_popup_open(widget, 1);
            }
            return 1;
        }
        if (notice == TKUI_SDL_INPUT_EVENT && event)
        {
            if (event->type == TKUI_SDL_EVENT_POINTER_DOWN ||
                event->type == TKUI_SDL_EVENT_POINTER_UP ||
                event->type == TKUI_SDL_EVENT_POINTER_MOVE)
            {
                int arrow = tkui_sdl_app_edit_button_at(widget, window, event->x, event->y) >= 0;
                if (event->type == TKUI_SDL_EVENT_POINTER_DOWN &&
                    event->button == TKUI_SDL_BUTTON_LEFT)
                {
                    widget->edit->combo_arrow_pressed = arrow;
                }
                if (widget->edit->combo_arrow_pressed)
                {
                    widget->state.pressed = arrow;
                    if (event->type == TKUI_SDL_EVENT_POINTER_UP && !arrow)
                    {
                        widget->edit->combo_arrow_pressed = 0;
                        return 1;
                    }
                    return 0;
                }
                return arrow && !window->input.captured ? 0 : -1;
            }
            if (event->type == TKUI_SDL_EVENT_KEY_DOWN)
            {
                int start, length;
                const char *preedit = tkui_sdl_edit_preedit(
                    tkui_sdl_edit_control_editor(widget->edit->control), &start, &length);
                if (*preedit)
                {
                    return -1;
                }
                if (event->key == TKUI_SDL_KEY_ESCAPE && widget->state.combo.edit_dirty)
                {
                    if (completion_selected(widget->edit))
                    {
                        return -1;
                    }
                    window->input_status = tkui_sdl_app_combo_revert(widget);
                    return 1;
                }
                if (event->key != TKUI_SDL_KEY_F4 && event->key != TKUI_SDL_KEY_UP &&
                    event->key != TKUI_SDL_KEY_DOWN)
                {
                    return -1;
                }
            }
            else if (event->type != TKUI_SDL_EVENT_WHEEL)
            {
                return -1;
            }
        }
        else
        {
            if (notice == TKUI_SDL_INPUT_REDRAW && !widget->state.pressed &&
                window->input.captured != widget->state.id &&
                !(event && event->type == TKUI_SDL_EVENT_POINTER_UP))
            {
                widget->edit->combo_arrow_pressed = 0;
            }
            return -1;
        }
    }
    if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        tkui_core_combo_search_reset(&widget->edit->combo_search);
        widget->edit->combo_composing = 0;
        widget->edit->focused =
            notice == TKUI_SDL_INPUT_FOCUS_GAINED && window->input.keyboard_active;
        if (notice == TKUI_SDL_INPUT_FOCUS_LOST && widget->state.app->combo_active == widget)
        {
            window->input_status = tkui_sdl_app_combo_popup_cancel(widget->state.app);
        }
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event)
    {
        if (event->type == TKUI_SDL_EVENT_COMPOSITION)
        {
            widget->edit->combo_composing =
                widget->state.combo.text_search_enabled && event->text && *event->text;
            return 1;
        }
        if (event->type == TKUI_SDL_EVENT_TEXT)
        {
            window->input_status = tkui_sdl_app_combo_search(widget, event->text);
            return 1;
        }
        if (event->type == TKUI_SDL_EVENT_KEY_DOWN && widget->edit->combo_composing)
        {
            /* The choice of candidate belongs to IME before TEXT or an empty COMPOSITION. */
            return 1;
        }
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_WHEEL &&
        tkui_core_tree_enabled(&tkui_sdl_app_tree, widget))
    {
        /* The router has already defined the field under the pointer; focus is not required, as in the native ComboBox. */
        index =
            tkui_core_combo_wheel(&widget->state.combo, widget->combo_items.count, event->delta_y);
        if (index != widget->state.combo.index)
        {
            window->input_status = tkui_sdl_app_combo_accept(widget, index);
        }
        return 1;
    }
    if (notice == TKUI_SDL_INPUT_ACTIVATE)
    {
        window->input_status = tkui_sdl_app_combo_popup_open(widget, 1);
        return 1;
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
        (event->key == TKUI_SDL_KEY_F4 || event->key == TKUI_SDL_KEY_ENTER || event->key == ' ' ||
         ((event->modifiers & TKUI_SDL_MOD_ALT) &&
          (event->key == TKUI_SDL_KEY_UP || event->key == TKUI_SDL_KEY_DOWN))))
    {
        window->input_status = tkui_sdl_app_combo_popup_open(widget, 1);
        return 1;
    }
    if (notice == TKUI_SDL_INPUT_EVENT && event && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
        !(event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)))
    {
        if (event->key == TKUI_SDL_KEY_DOWN || event->key == TKUI_SDL_KEY_RIGHT)
        {
            index = index < widget->combo_items.count - 1 ? index + 1 : index;
            handled = 1;
        }
        else if (event->key == TKUI_SDL_KEY_UP || event->key == TKUI_SDL_KEY_LEFT)
        {
            index = index > 0 ? index - 1 : widget->combo_items.count ? 0 : -1;
            handled = 1;
        }
        else if (event->key == TKUI_SDL_KEY_HOME || event->key == TKUI_SDL_KEY_END)
        {
            index = !widget->combo_items.count        ? -1
                    : event->key == TKUI_SDL_KEY_HOME ? 0
                                                      : widget->combo_items.count - 1;
            handled = 1;
        }
        else if (event->key == TKUI_SDL_KEY_PAGE_UP || event->key == TKUI_SDL_KEY_PAGE_DOWN)
        {
            int page = widget->state.combo.max_visible_items;
            if (widget->combo_items.count)
            {
                index = event->key == TKUI_SDL_KEY_PAGE_UP
                            ? (index < page ? 0 : index - page)
                            : (widget->combo_items.count - 1 - index < page
                                   ? widget->combo_items.count - 1
                                   : index + page);
            }
            handled = 1;
        }
        if (handled && index != widget->state.combo.index)
        {
            window->input_status = tkui_sdl_app_combo_accept(widget, index);
        }
    }
    tkui_sdl_canvas_invalidate(window->canvas, NULL);
    return handled;
}
#endif

/**
 * @brief Copy the UTF-8 hint regardless of the committed value.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param text The copyable single-line UTF-8 string with zero, not NULL; empty removes the hint.
 * @return OK or error; reject retains the previous hint.
 */
tkui_status tkui_combo_box_set_placeholder_utf8(tkui_widget *widget, const char *text)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(widget->state.app);
        status = tkui_sdl_edit_control_set_placeholder(widget->edit->control, text);
        if (status == TKUI_OK)
        {
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        tkui_sdl_app_sdk_leave(widget->state.app, guard);
    }
    return tkui_sdl_app_complete(widget->state.app, status);
#else
    (void)text;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Copy UTF-8 tooltip without reading values and without allocations.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param buffer Output of sufficient capacity or NULL for size request.
 * @param capacity Capacity in bytes with zero; small buffer is retained.
 * @return Required bytes with zero, or 0 if error.
 */
size_t tkui_combo_box_get_placeholder_utf8(const tkui_widget *widget, char *buffer, size_t capacity)
{
    if (combo_check(widget) != TKUI_OK)
    {
        return 0;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        const char *text = tkui_sdl_edit_control_placeholder(widget->edit->control);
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
 * @brief Changes the limit of visible rows and closes the panel with the previous geometry.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param count Number of rows visible at the same time 1..1000.
 * @return OK or error; wrong number saves properties and popup.
 */
tkui_status tkui_combo_box_set_max_visible_items(tkui_widget *widget, int count)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (count < 1 || count > 1000)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (count != widget->state.combo.max_visible_items && widget->state.app->combo_active == widget)
    {
        status = tkui_sdl_app_combo_popup_cancel(widget->state.app);
    }
#endif
    if (status == TKUI_OK)
    {
        widget->state.combo.max_visible_items = count;
    }
    return tkui_sdl_app_complete(widget->state.app, status);
}

/**
 * @brief Shows a popup of a non-empty available list and assigns a logical focus.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return OK or error; repeated show keeps the panel open, callbacks are retained guard.
 */
tkui_status tkui_combo_box_show_popup(tkui_widget *widget)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_sdl_app_dispatch_begin(app);
        tkui_focus(widget);
        status = tkui_app_last_status(app);
        if (status == TKUI_OK && !widget->state.dead)
        {
            status = tkui_sdl_app_combo_popup_open(widget, 0);
        }
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Cancels the popup of this list without changing the selection and events.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return OK or SDK error; closed or foreign panel is not changed.
 */
tkui_status tkui_combo_box_hide_popup(tkui_widget *widget)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (widget->state.app->combo_active == widget)
    {
        status = tkui_sdl_app_combo_popup_cancel(widget->state.app);
    }
    return tkui_sdl_app_complete(widget->state.app, status);
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Enables search by typing and clears the accumulated prefix/composition.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param enabled Zero disables search, any other value allows.
 * @return OK or SDK error; open panel is cancelled before mode change.
 */
tkui_status tkui_combo_box_set_text_search_enabled(tkui_widget *widget, int enabled)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_sdl_app_sdk_guard guard = tkui_sdl_app_sdk_enter(widget->state.app);
        if (widget->state.app->combo_active == widget)
        {
            status = tkui_sdl_app_combo_popup_cancel(widget->state.app);
        }
        if (status == TKUI_OK && !widget->state.combo.editable)
        {
            status = tkui_sdl_edit_control_search_focus(widget->edit->control, 0);
        }
        if (status == TKUI_OK)
        {
            tkui_core_combo_search_reset(&widget->edit->combo_search);
            widget->edit->combo_composing = 0;
            widget->state.combo.text_search_enabled = enabled != 0;
        }
        tkui_sdl_app_sdk_leave(widget->state.app, guard);
    }
#else
    (void)enabled;
    status = TKUI_ERROR_UNSUPPORTED;
#endif
    return tkui_sdl_app_complete(widget->state.app, status);
}

/**
 * @brief Returns the search-by-type configuration.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return 1 if search is allowed, otherwise 0; incorrect handle sets last_status.
 */
int tkui_combo_box_get_text_search_enabled(const tkui_widget *widget)
{
    return combo_check(widget) == TKUI_OK ? widget->state.combo.text_search_enabled : 0;
}

/**
 * @brief Switches the general editor between input and selection, keeping the checked item.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param editable A non-zero value includes input; zero discards free text/draft.
 * @return OK or error. Until the model is written, failure saves the mode and the test result.
 */
tkui_status tkui_combo_box_set_editable(tkui_widget *widget, int editable)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    editable = editable != 0;
    if (widget->state.combo.editable == editable)
    {
        return TKUI_OK;
    }
#ifdef TACTIK_SDL_APP_TEXT
    {
        tkui_app *app = widget->state.app;
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        tkui_sdl_app_sdk_guard guard;
        tkui_edit_write *write = NULL;
        tkui_sdl_app_dispatch_begin(app);
        guard = tkui_sdl_app_sdk_enter(app);
        if (!editable)
        {
            int index = widget->state.combo.index;
            status =
                tkui_edit_model_prepare_set(widget->edit->model,
                                            index >= 0 ? widget->combo_items.items[index].text : "",
                                            &write);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_app_combo_popup_cancel_branch(widget);
        }
        if (status == TKUI_OK)
        {
            status = tkui_sdl_edit_control_focus(widget->edit->control, 0);
        }
        if (status == TKUI_OK)
        {
            tkui_edit_model_commit_set(write);
            write = NULL;
            tkui_edit_model_read_only(widget->edit->model, !editable);
            widget->state.combo.editable = editable;
            tkui_sdl_app_validation_refresh(widget);
            widget->state.combo.edit_dirty = widget->state.edit.pending = 0;
            ++widget->state.combo.edit_revision;
            widget->edit->focused = widget->edit->caret_visible = 0;
            widget->edit->combo_composing = 0;
            tkui_core_combo_search_reset(&widget->edit->combo_search);
            tkui_free(widget->edit->combo_committed);
            widget->edit->combo_committed = NULL;
            status = tkui_sdl_edit_control_refresh(widget->edit->control);
            if (status == TKUI_OK)
            {
                status = tkui_sdl_app_layout_window(window);
            }
            tkui_sdl_canvas_invalidate(window->canvas, NULL);
        }
        tkui_edit_model_discard_set(write);
        tkui_sdl_app_sdk_leave(app, guard);
        return tkui_sdl_app_dispatch_end(app, status);
    }
#else
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Sets the future commit policy without changing the items and draft.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param policy NONE..ALPHABETICAL.
 * @return OK or ARGUMENT/error handle; incorrect value saves policy.
 */
tkui_status tkui_combo_box_set_insert_policy(tkui_widget *widget, tkui_combo_insert_policy policy)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (policy < TKUI_COMBO_INSERT_NONE || policy > TKUI_COMBO_INSERT_ALPHABETICAL)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.combo.insert_policy = policy;
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Returns a free text validation policy.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return Current policy or NONE if handle is invalid.
 */
tkui_combo_insert_policy tkui_combo_box_get_insert_policy(const tkui_widget *widget)
{
    return combo_check(widget) == TKUI_OK ? widget->state.combo.insert_policy
                                          : TKUI_COMBO_INSERT_NONE;
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Restores a committed paragraph or free text after a draft is cancelled.
 * @param widget Live ComboBox under external dispatch guard, not NULL.
 * @return OK or preparation error; failure saves draft and dirty.
 */
tkui_status tkui_sdl_app_combo_revert(tkui_widget *widget)
{
    int index = widget->state.combo.index;
    const char *text = index >= 0                      ? widget->combo_items.items[index].text
                       : widget->edit->combo_committed ? widget->edit->combo_committed
                                                       : "";
    tkui_edit_write *write = NULL;
    tkui_status status = tkui_edit_model_prepare_set(widget->edit->model, text, &write);
    if (status == TKUI_OK)
    {
        tkui_edit_model_commit_set(write);
        widget->state.combo.edit_dirty = widget->state.edit.pending = 0;
        ++widget->state.combo.edit_revision;
        status = tkui_sdl_edit_control_refresh(widget->edit->control);
    }
    return status;
}

/**
 * @brief Commits draft after TEXT_SUBMITTED and validation with check of callbacks changes.
 * @param widget Live ComboBox under external dispatch guard, not NULL.
 * @return OK, VALIDATION on undo/obsolete or technical error; callbacks may close the window.
 */
tkui_status tkui_sdl_app_combo_commit(tkui_widget *widget)
{
    tkui_combo_state *state = &widget->state.combo;
    tkui_sdl_app_edit *edit = widget->edit;
    tkui_status status = TKUI_OK;
    char *snapshot;
    size_t bytes;
    unsigned revision;
    int cancel = 0, handled = 0, start, length;
    if (!state->editable || !state->edit_dirty || state->submitting ||
        widget->state.edit.finishing || !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
        !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL) ||
        *tkui_sdl_edit_preedit(tkui_sdl_edit_control_editor(edit->control), &start, &length))
    {
        return TKUI_OK;
    }
    bytes = strlen(tkui_edit_model_text(edit->model)) + 1;
    snapshot = (char *)tkui_alloc(bytes);
    if (!snapshot)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(snapshot, tkui_edit_model_text(edit->model), bytes);
    revision = state->edit_revision;
    state->submitting = 1;
    if (tkui_core_combo_edit_match(&widget->combo_items, snapshot) < 0)
    {
        status = tkui_sdl_app_text_event(
            widget, TKUI_TEXT_SUBMITTED, snapshot, state->index, &cancel, &handled);
    }
    if (status == TKUI_OK && (widget->state.dead || !state->editable ||
                              !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
                              !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL)))
    {
        status = TKUI_ERROR_VALIDATION;
    }
    if (status == TKUI_OK && cancel)
    {
        status = tkui_sdl_app_combo_revert(widget);
        if (status == TKUI_OK)
        {
            status = TKUI_ERROR_VALIDATION;
        }
    }
    if (status == TKUI_OK && !handled && revision != state->edit_revision)
    {
        status = TKUI_ERROR_VALIDATION;
    }
    if (status == TKUI_OK)
    {
        revision = state->edit_revision;
        status = tkui_sdl_app_edit_validate(widget);
        if (status == TKUI_OK &&
            (widget->state.dead || !state->editable || revision != state->edit_revision ||
             !tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) ||
             !tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL)))
        {
            status = TKUI_ERROR_VALIDATION;
        }
    }
    if (status == TKUI_OK && !handled)
    {
        revision = state->edit_revision;
        status = combo_apply(widget, 6, 0, snapshot, NULL);
        if (status == TKUI_OK && !widget->state.dead && state->editable &&
            state->edit_revision == revision + 1 &&
            tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) &&
            tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL))
        {
            revision = state->edit_revision;
            tkui_sdl_app_value_event(widget, TKUI_ACTIVATE, state->index);
            if (widget->state.dead || !state->editable || revision != state->edit_revision)
            {
                status = TKUI_ERROR_VALIDATION;
            }
        }
        else if (status == TKUI_OK)
        {
            status = TKUI_ERROR_VALIDATION;
        }
    }
    else if (status == TKUI_OK)
    {
        state->edit_dirty = 0;
    }
    if (status == TKUI_OK)
    {
        widget->state.edit.pending = 1;
    }
    state->submitting = 0;
    tkui_free(snapshot);
    return status;
}
#endif

/**
 * @brief Sets the mode of completion, preserving text and selection.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @param completion NONE or INLINE.
 * @return OK or handle/ARGUMENT error; wrong mode does not change the configuration.
 */
tkui_status tkui_combo_box_set_completion(tkui_widget *widget, tkui_combo_completion completion)
{
    tkui_status status = combo_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (completion != TKUI_COMBO_COMPLETION_NONE && completion != TKUI_COMBO_COMPLETION_INLINE)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    widget->state.combo.completion = completion;
#ifdef TACTIK_SDL_APP_TEXT
    widget->edit->combo_completion_end = 0;
#endif
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads the current add-on mode.
 * @param widget A non-null, live ComboBox on its UI thread.
 * @return Saved mode or NONE if handle is wrong.
 */
tkui_combo_completion tkui_combo_box_get_completion(const tkui_widget *widget)
{
    return combo_check(widget) == TKUI_OK ? widget->state.combo.completion
                                          : TKUI_COMBO_COMPLETION_NONE;
}
