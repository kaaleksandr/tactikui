/** @file tkui_sdl_app_validation.c @brief Public UTF-8 check of the SDL tree on the common state. */
#include "tkui_sdl_app_internal.h"
#include <tactik/core/tkui_events.h>
#include <tactik/core/tkui_validation.h>
#include <tactik/tkui_utf8.h>
#include <string.h>

/**
 * @brief Reconciliates the field error with the input mode and updates its display.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @return Returns nothing. If the error sign changes, requests a redrawing.
 */
void tkui_sdl_app_validation_refresh(tkui_widget *widget)
{
    tkui_validation_state *state = &widget->state.validation;
    int invalid;

    /* In selection mode, the rules are retained. Their previous error no longer applies to the field. */
    if (widget->state.kind == TKUI_COMBO_BOX && !widget->state.combo.editable)
    {
        state->rule_error = TKUI_TEXT_VALIDATION_ERROR_NONE;
    }
    invalid = widget->validation_error || state->cancelled ||
              state->rule_error != TKUI_TEXT_VALIDATION_ERROR_NONE;
    if (state->invalid != invalid)
    {
        tkui_window *window = (tkui_window *)tkui_core_tree_root(&tkui_sdl_app_tree, widget);
        state->invalid = invalid;
        if (window->canvas)
        {
            tkui_sdl_canvas_invalidate(window->canvas, &widget->state.layout_bounds);
        }
    }
}

/**
 * @brief Returns a non-modifiable UTF-8 message of the built-in failure reason.
 * @param error Reason for refusal; unknown values are not reported.
 * @return Borrowed string of process lifetime; not NULL, empty for no reason.
 */
static const char *validation_message(tkui_text_validation_error error)
{
    switch (error)
    {
        case TKUI_TEXT_VALIDATION_ERROR_REQUIRED:
            return "This field is required.";
        case TKUI_TEXT_VALIDATION_ERROR_UTF16:
        case TKUI_TEXT_VALIDATION_ERROR_UTF8:
            return "The text contains an invalid Unicode character.";
        case TKUI_TEXT_VALIDATION_ERROR_TOO_SHORT:
            return "The text is too short.";
        case TKUI_TEXT_VALIDATION_ERROR_TOO_LONG:
            return "The text is too long.";
        case TKUI_TEXT_VALIDATION_ERROR_INTEGER:
            return "Enter a decimal integer.";
        case TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE:
            return "The number is outside the allowed range.";
        default:
            return "";
    }
}

/**
 * @brief Resolves the field message equally for the ABI and the system tree.
 * @param widget Borrowed live record of UI thread, not NULL.
 * @return Borrowed UTF-8 without allocations, empty string if no message.
 */
const char *tkui_sdl_app_validation_message(const tkui_widget *widget)
{
    return widget->validation_error ? widget->validation_error
                                    : validation_message(widget->state.validation.rule_error);
}

/**
 * @brief Saves the independent manual UTF-8 message or clears it without VALIDATING/CHANGE.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @param message Copyable UTF-8 up to 65536 bytes; NULL/empty strings delete the message.
 * @return OK or validation/format/memory error; failure saves the previous message.
 */
tkui_status tkui_set_validation_error_utf8(tkui_widget *widget, const char *message)
{
    char *copy = NULL;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (message && *message)
    {
        size_t bytes;
        if (!tkui_utf8_validate(message))
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        }
        bytes = strlen(message) + 1;
        if (bytes > 65537)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_FORMAT);
        }
        copy = (char *)tkui_alloc(bytes);
        if (!copy)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_MEMORY);
        }
        memcpy(copy, message, bytes);
    }
    tkui_free(widget->validation_error);
    widget->validation_error = copy;
    widget->state.validation.cancelled = 0;
    tkui_sdl_app_validation_refresh(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads a manual UTF-8 message with priority over the built-in fail message.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @param buffer Output without intersection with message or NULL for counting.
 * @param capacity Available bytes with zero; small buffer is saved, NULL is ignored.
 * @return Required bytes with zero, 1 without message, 0 if check failed; no allocations.
 */
size_t tkui_get_validation_error_utf8(const tkui_widget *widget, char *buffer, size_t capacity)
{
    const char *text;
    size_t required;
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK)
    {
        return 0;
    }
    text = tkui_sdl_app_validation_message(widget);
    required = strlen(text) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, text, required);
    }
    return required;
}

/**
 * @brief Reads a message into the platform wchar_t without allocations.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @param buffer Output of sufficient capacity or NULL for size request.
 * @param capacity Capacity in wchar_t with zero; small buffer is saved, NULL is ignored.
 * @return Required wchar_t with zero, 1 without message, 0 if validation fails.
 */
size_t tkui_get_validation_error(const tkui_widget *widget, wchar_t *buffer, size_t capacity)
{
    const char *text;
    size_t required;
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK)
    {
        return 0;
    }
    text = tkui_sdl_app_validation_message(widget);
    required = tkui_sdl_app_wide_range(text, 0, strlen(text), NULL);
    if (buffer && capacity >= required)
    {
        tkui_sdl_app_wide_range(text, 0, strlen(text), buffer);
    }
    return required;
}

/**
 * @brief Copy built-in EditLine/NumberBox/ComboBox rules without running checks and memory allocation.
 * @param widget Borrowed from the live EditLine/NumberBox/ComboBox UI thread; not NULL.
 * @param rules Borrowing agreed rules or NULL to remove; copied.
 * @return OK or check/argument error; reject preserves previous rules and results.
 */
tkui_status tkui_set_text_validation_rules(tkui_widget *widget,
                                           const tkui_text_validation_rules *rules)
{
    tkui_text_validation_rules value;
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if ((widget->state.kind != TKUI_EDIT_LINE && widget->state.kind != TKUI_NUMBER_BOX &&
         widget->state.kind != TKUI_COMBO_BOX) ||
        (rules && !tkui_core_validation_rules_valid(rules)))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    tkui_text_validation_rules_init(&value);
    if (rules)
    {
        value = *rules;
        value.required = value.required != 0;
    }
    widget->state.validation.rules = value;
    widget->state.validation.rules_enabled = rules != NULL;
    widget->state.validation.rule_error = TKUI_TEXT_VALIDATION_ERROR_NONE;
    tkui_sdl_app_validation_refresh(widget);
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads a copy of EditLine/NumberBox/ComboBox rules or settings without restrictions.
 * @param widget Borrowed from the live EditLine/NumberBox/ComboBox UI thread; not NULL.
 * @param rules Required exit; saved on error.
 * @return OK or check/argument error; no allocations.
 */
tkui_status tkui_get_text_validation_rules(const tkui_widget *widget,
                                           tkui_text_validation_rules *rules)
{
    tkui_status status = tkui_sdl_app_widget_check((tkui_widget *)widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!rules || (widget->state.kind != TKUI_EDIT_LINE && widget->state.kind != TKUI_NUMBER_BOX &&
                   widget->state.kind != TKUI_COMBO_BOX))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    if (widget->state.validation.rules_enabled)
    {
        *rules = widget->state.validation.rules;
    }
    else
    {
        tkui_text_validation_rules_init(rules);
    }
    return tkui_sdl_app_remember(widget->state.app, TKUI_OK);
}

/**
 * @brief Reads the built-in reason for the last EditLine/NumberBox/ComboBox failure without re-checking.
 * @param widget Borrowed from the live EditLine/NumberBox/ComboBox UI thread; not NULL.
 * @return The reason or NONE if there is no denial/access error.
 */
tkui_text_validation_error tkui_get_text_validation_error(const tkui_widget *widget)
{
    if (tkui_sdl_app_widget_check((tkui_widget *)widget) != TKUI_OK)
    {
        return TKUI_TEXT_VALIDATION_ERROR_NONE;
    }
    if ((widget->state.kind != TKUI_EDIT_LINE && widget->state.kind != TKUI_NUMBER_BOX &&
         widget->state.kind != TKUI_COMBO_BOX))
    {
        tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
        return TKUI_TEXT_VALIDATION_ERROR_NONE;
    }
    return widget->state.validation.rule_error;
}

/**
 * @brief Reads the general invalid manual message, rules, and callback cancellation.
 * @param widget Borrowed live node of UI thread; not NULL.
 * @return 0/1 state or 0 if check failed.
 */
int tkui_has_validation_error(const tkui_widget *widget)
{
    return tkui_sdl_app_widget_check((tkui_widget *)widget) == TKUI_OK
               ? widget->state.validation.invalid
               : 0;
}

/**
 * @brief Checks the snapshot of text against the field rules and passes it to the VALIDATING handler.
 * @param widget Borrowed live node of UI thread; not NULL, focus does not change.
 * @return OK, VALIDATION, or read or memory error. Re-entry and removal of the field by the
 *     handler returns ARGUMENT.
 * @note The snapshot preserves the text, rules, and applicability of the rules at the start of the call.
 */
tkui_status tkui_validate(tkui_widget *widget)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    tkui_app *app;
    tkui_validation_state *state;
    tkui_text_validation_rules rules;
    tkui_text_validation_error error = TKUI_TEXT_VALIDATION_ERROR_NONE;
    char *snapshot = NULL;
    int handler, check_rules, cancel = 0;
    size_t required;
    if (status != TKUI_OK)
    {
        return status;
    }
    app = widget->state.app;
    state = &widget->state.validation;
    if (state->running)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    handler = widget->state.binding &&
              (widget->state.binding->handler || widget->state.binding->handler_utf8);
    check_rules = state->rules_enabled &&
                  (widget->state.kind != TKUI_COMBO_BOX || widget->state.combo.editable);
    rules = state->rules;
    if (!handler && !check_rules)
    {
        state->cancelled = 0;
        state->rule_error = TKUI_TEXT_VALIDATION_ERROR_NONE;
        tkui_sdl_app_validation_refresh(widget);
        return tkui_sdl_app_remember(app, state->invalid ? TKUI_ERROR_VALIDATION : TKUI_OK);
    }
    tkui_sdl_app_dispatch_begin(app);
    state->running = 1;
    /* One getter provides the same text that the application sees for any type of field. */
    required = tkui_get_text_utf8(widget, NULL, 0);
    if (!required)
    {
        status = app->state.last_status;
    }
    else
    {
        snapshot = (char *)tkui_alloc(required);
        if (!snapshot)
        {
            status = TKUI_ERROR_MEMORY;
        }
        else if (!tkui_get_text_utf8(widget, snapshot, required))
        {
            status = app->state.last_status;
        }
    }
    if (status == TKUI_OK && check_rules)
    {
        status = tkui_core_validate_utf8(snapshot, &rules, &error);
    }
    if (status == TKUI_OK)
    {
        tkui_text_validation_error previous_error = state->rule_error;
        int previous_cancelled = state->cancelled;

        state->rule_error = error;
        state->cancelled = 0;
        tkui_sdl_app_validation_refresh(widget);
        status = tkui_sdl_app_text_event(widget, TKUI_VALIDATING, snapshot, 0, &cancel, NULL);
        if (widget->state.dead)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        else
        {
            /* If wchar_t is out of memory, the event has not yet been delivered. */
            if (status != TKUI_OK)
            {
                error = previous_error;
                cancel = previous_cancelled;
            }
            state->rule_error = error;
            state->cancelled = cancel != 0;
            tkui_sdl_app_validation_refresh(widget);
            /* The handler may have disabled input. The current call is responsible for the source snapshot. */
            if (status == TKUI_OK && (error != TKUI_TEXT_VALIDATION_ERROR_NONE || state->invalid))
            {
                status = TKUI_ERROR_VALIDATION;
            }
        }
    }
    tkui_free(snapshot);
    state->running = 0;
    return tkui_sdl_app_dispatch_end(app, status);
}

/**
 * @brief Determines whether the field is included in the form validation at the current tree state.
 * @param node Borrowed node under form hold; not NULL.
 * @param context Unused adapter context; NULL is allowed.
 * @return 1 for live visible and accessible fields, including read-only fields, otherwise 0.
 */
static int validation_candidate(const void *node, void *context)
{
    const tkui_widget *widget = (const tkui_widget *)node;
    (void)context;

    switch (widget->state.kind)
    {
        case TKUI_EDIT_LINE:
        case TKUI_NUMBER_BOX:
        case TKUI_COMBO_BOX:
        case TKUI_CHECKBOX:
        case TKUI_RADIO_BUTTON:
        case TKUI_TOGGLE_BUTTON:
        case TKUI_TOGGLE_SPLIT_BUTTON:
        case TKUI_TOGGLE_SWITCH:
        case TKUI_SLIDER:
        case TKUI_RATING_CONTROL:
        case TKUI_CALENDAR:
        case TKUI_CALENDAR_DATE_PICKER:
        case TKUI_DATE_PICKER:
        case TKUI_TIME_PICKER:
        case TKUI_LIST_BOX:
        case TKUI_LIST_VIEW:
        case TKUI_TREE_VIEW:
            /* The previous field handler could have hidden the tab or disabled the container. */
            return !widget->state.dead && tkui_core_tree_enabled(&tkui_sdl_app_tree, widget) &&
                   tkui_core_tree_visible(&tkui_sdl_app_tree, widget, NULL, NULL);
        default:
            return 0;
    }
}

/**
 * @brief Checks a single snapshot field according to the same rules as a single call.
 * @param node Borrowed visible and accessible field under form hold; not NULL.
 * @param context Unused adapter context; NULL is allowed.
 * @return The result of tkui_validate; callbacks can hide, add, and close nodes.
 */
static tkui_status validation_field(void *node, void *context)
{
    (void)context;
    return tkui_validate((tkui_widget *)node);
}

/**
 * @brief Checks a snapshot of the visible available fields of the subtree, including the root-field.
 * @param root Borrowed live node of UI thread; not NULL, focus does not change.
 * @param first_invalid Optional output of the first live error field; before NULL check.
 * @return OK, VALIDATION or error; new fields are deferred, closing root returns ARGUMENT.
 * @note The composition of the image is logged before the first event. The visibility and
 * accessibility of each field is checked again before its processor.
 */
tkui_status tkui_validate_form(tkui_widget *root, tkui_widget **first_invalid)
{
    tkui_app *app;
    uint64_t invalid_id = 0;
    tkui_status status;
    if (first_invalid)
    {
        *first_invalid = NULL;
    }
    status = tkui_sdl_app_widget_check(root);
    if (status != TKUI_OK)
    {
        return status;
    }
    app = root->state.app;
    if (root->state.validation.form_running || root->state.validation.running)
    {
        return tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
    }
    tkui_sdl_app_dispatch_begin(app);
    root->state.validation.form_running = 1;
    status = tkui_core_validate_form(
        &tkui_sdl_app_tree, root, validation_candidate, validation_field, NULL, &invalid_id);
    root->state.validation.form_running = 0;
    status = tkui_sdl_app_dispatch_end(app, status);
    if (first_invalid && invalid_id)
    {
        /* A deferred destructor could close the first error field after completing the bypass. */
        *first_invalid = tkui_app_find_widget(app, invalid_id);
    }
    return tkui_sdl_app_remember(app, status);
}
