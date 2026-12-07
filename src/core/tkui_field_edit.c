/** @file tkui_field_edit.c @brief General guard and deferred edit for Enter/focus lost. */
#include "tkui_field_edit.h"
#include "tkui_edit_model.h"
#include "tkui_widget_state.h"
#include "tkui_events.h"
#include <limits.h>
#include <string.h>

/**
 * @brief Checks the readiness and unpending the previous pending until user checks.
 * @param state A modifiable UI thread entry; not NULL.
 * @param reason ENTER or FOCUS_LOST.
 * @param read_only A non-zero value prohibits completion.
 * @param enabled Effective accessibility with parental consideration.
 * @param visible Effective visibility with parental consideration.
 * @param started Required output 0/1, not matched by state fields.
 * @return OK or ARGUMENT; re-entry does not change state.
 */
tkui_status tkui_field_edit_begin(tkui_field_edit_state *state,
                                  tkui_edit_finish_reason reason,
                                  int read_only,
                                  int enabled,
                                  int visible,
                                  int *started)
{
    if (!started)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *started = 0;
    if (!state || state->finishing ||
        (reason != TKUI_EDIT_FINISH_ENTER && reason != TKUI_EDIT_FINISH_FOCUS_LOST))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (read_only || !enabled || !visible || state->composing ||
        (reason == TKUI_EDIT_FINISH_FOCUS_LOST && !state->pending))
    {
        return TKUI_OK;
    }
    /* A new change from VALIDATING/FINISHED will put it back in pending and will not be lost. */
    state->finishing = 1;
    state->pending = 0;
    *started = 1;
    return TKUI_OK;
}

/**
 * @brief Terminates the attempt, saving the retry or retry request.
 * @param state The record to be modified is either NULL; an inactive attempt is ignored.
 * @param status Check/image/event result; any error requires re-check.
 * @return Nothing is returned; no memory is allocated, composing is not changed.
 */
void tkui_field_edit_end(tkui_field_edit_state *state, tkui_status status)
{
    if (state && state->finishing)
    {
        state->finishing = 0;
        if (status != TKUI_OK)
        {
            state->pending = 1;
        }
    }
}

/**
 * @brief Keeps the UTF-8 source for the time of checking and delivering the actual completion snapshot.
 * @param source Unchangeable borrowed record until return, including callbacks; not NULL.
 * @param reason ENTER or FOCUS_LOST.
 * @param enabled Effective accessibility with parental consideration.
 * @param visible Effective visibility with parental consideration.
 * @return OK or error; pending after error and new commit from callback are saved.
 * @note The optional source.emit gets an independent UTF-8 snapshot for backend conversion.
 */
tkui_status tkui_field_edit_finish_utf8(const tkui_field_edit_utf8_source *source,
                                        tkui_edit_finish_reason reason,
                                        int enabled,
                                        int visible)
{
    tkui_widget_state *state;
    tkui_binding *binding;
    tkui_status status;
    tkui_event_utf8 event = { 0 };
    char *snapshot = NULL;
    int started;
    if (!source || !source->state || !source->widget || !source->model || !source->dispatch_depth ||
        *source->dispatch_depth < 0 || *source->dispatch_depth >= INT_MAX - 1 ||
        source->state->dead)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    state = source->state;
    status = tkui_field_edit_begin(&state->edit,
                                   reason,
                                   tkui_edit_model_is_read_only(source->model),
                                   enabled,
                                   visible,
                                   &started);
    if (status != TKUI_OK || !started)
    {
        return status;
    }
    ++*source->dispatch_depth;
    if (source->validate)
    {
        status = source->validate(source->context);
    }
    if (status == TKUI_OK && !state->dead)
    {
        binding = state->binding;
        if (binding && binding->handler && !source->emit)
        {
            status = TKUI_ERROR_ARGUMENT;
        }
        else if (binding && (binding->handler_utf8 || (binding->handler && source->emit)))
        {
            const char *text = tkui_edit_model_text(source->model);
            size_t bytes = strlen(text) + 1;
            snapshot = (char *)tkui_alloc(bytes);
            if (!snapshot)
            {
                status = TKUI_ERROR_MEMORY;
            }
            else
            {
                /* VALIDATING could normalize the value: FINISHED gets a new independent snapshot. */
                memcpy(snapshot, text, bytes);
                if (source->emit)
                {
                    status = source->emit(source->context, snapshot, reason);
                }
                else
                {
                    event.type = TKUI_EDITING_FINISHED;
                    event.source = source->widget;
                    event.value = reason;
                    event.index = -1;
                    event.text = snapshot;
                    tkui_events_dispatch_utf8(source->dispatch_depth, binding, &event);
                }
            }
        }
    }
    if (!state->dead)
    {
        tkui_field_edit_end(&state->edit, status);
    }
    tkui_free(snapshot);
    --*source->dispatch_depth;
    return status;
}
