/** @file tkui_sdl_label.c @brief Composed SDL Label with readonly mouse/clipboard and common view. */
#include "tkui_sdl_label.h"
#include <tactik/core/tkui_hit.h>
#include <string.h>

/** @brief Capture belongs to the router; caption generation cancels drag after software replacement. */
struct tkui_sdl_label
{
    tkui_sdl_window *window;
    tkui_label_model *model;
    tkui_label_view *view;
    tkui_sdl_label_clipboard_write write;
    void *clipboard_context;
    tkui_core_rect bounds;
    tkui_text_alignment alignment;
    int padding_x, padding_y, wrap, prepared, focused, dragging, busy;
    size_t drag_anchor;
    uint64_t drag_revision;
    tkui_text_block_caret active;
    uint64_t active_revision;
    size_t observed_anchor, observed_caret;
    int active_valid, preferred_valid, preferred_x;
    int word_drag;
    int borrowed_view;
    size_t word_first, word_last;
};

/**
 * @brief Converts the SDL error to a general control status.
 * @param status The SDL service code.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM.
 */
static tkui_status label_sdl_status(tkui_sdl_status status)
{
    if (status == TKUI_SDL_OK)
    {
        return TKUI_OK;
    }
    if (status == TKUI_SDL_THREAD)
    {
        return TKUI_ERROR_THREAD;
    }
    if (status == TKUI_SDL_MEMORY)
    {
        return TKUI_ERROR_MEMORY;
    }
    return status == TKUI_SDL_ARGUMENT ? TKUI_ERROR_ARGUMENT : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Checks the stream before reading fields and prevents re-entry via resolver/clipboard.
 * @param control Borrowed controller or NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; fields remain unchanged.
 */
static tkui_status label_check(const tkui_sdl_label *control)
{
    tkui_status status;
    if (!control)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = label_sdl_status(tkui_sdl_check_thread());
    if (status != TKUI_OK)
    {
        return status;
    }
    return control->busy ? TKUI_ERROR_ARGUMENT : TKUI_OK;
}

/**
 * @brief Creates a controller and a custom view after checking the UI thread window.
 * @param window Borrowed live window; not NULL.
 * @param model Borrowed model; not NULL.
 * @param font Borrowing physical font; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM.
 */
tkui_status tkui_sdl_label_create(tkui_sdl_window *window,
                                  tkui_label_model *model,
                                  tkui_text_font *font,
                                  tkui_sdl_label **result)
{
    tkui_sdl_label *control;
    tkui_sdl_size size;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!window || !model || !font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = label_sdl_status(tkui_sdl_window_size(window, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    control = (tkui_sdl_label *)tkui_alloc(sizeof(*control));
    if (!control)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = tkui_label_view_create(model, font, &control->view);
    if (status != TKUI_OK)
    {
        tkui_free(control);
        return status;
    }
    control->window = window;
    control->model = model;
    *result = control;
    return TKUI_OK;
}

/**
 * @brief Connects the controller to the external view after checking the window and UI thread.
 * @param window Borrowed active window; not NULL.
 * @param model Borrowed view model; not NULL, lives until bind/destroy.
 * @param view Borrowing representation of model; not NULL, lives until bind/destroy.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or validation/memory error; external resources are not changed.
 */
tkui_status tkui_sdl_label_create_borrowed(tkui_sdl_window *window,
                                           tkui_label_model *model,
                                           tkui_label_view *view,
                                           tkui_sdl_label **result)
{
    tkui_sdl_size size;
    tkui_sdl_label *control;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!window || !model || !view)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = label_sdl_status(tkui_sdl_window_size(window, &size));
    if (status != TKUI_OK)
    {
        return status;
    }
    control = (tkui_sdl_label *)tkui_alloc(sizeof(*control));
    if (!control)
    {
        return TKUI_ERROR_MEMORY;
    }
    control->window = window;
    control->model = model;
    control->view = view;
    control->borrowed_view = 1;
    *result = control;
    return TKUI_OK;
}

/**
 * @brief Publish new external model/view without changing ownership and settings of the clipboard.
 * @param control The external view controller is outside the active call; not NULL.
 * @param model New borrowed view model; not NULL.
 * @param view New borrowed view model; not NULL.
 * @return OK without allocations or check error; old resources are deleted by the owner after success.
 */
tkui_status tkui_sdl_label_bind(tkui_sdl_label *control,
                                tkui_label_model *model,
                                tkui_label_view *view)
{
    tkui_status status = label_check(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!control->borrowed_view || !model || !view)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    control->model = model;
    control->view = view;
    control->dragging = 0;
    control->active_valid = 0;
    control->preferred_valid = 0;
    control->prepared = 0;
    return TKUI_OK;
}

/**
 * @brief Releases the controller and only its own view, keeping the borrowed resources.
 * @param control The controller being passed is either NULL, or out of the active operation.
 * @return OK or stream/re-entry error; ownership is retained on error.
 */
tkui_status tkui_sdl_label_destroy(tkui_sdl_label *control)
{
    tkui_status status;
    if (!control)
    {
        return TKUI_OK;
    }
    status = label_check(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!control->borrowed_view)
    {
        tkui_label_view_destroy(control->view);
    }
    tkui_free(control);
    return TKUI_OK;
}

/**
 * @brief Changes the physical font without changing the selection, and cancels the old drag.
 * @param control Changeable controller; not NULL.
 * @param font Borrowed new font; not NULL.
 * @return OK or argument/stream/service error.
 */
tkui_status tkui_sdl_label_set_font(tkui_sdl_label *control, tkui_text_font *font)
{
    tkui_status status = label_check(control);
    if (status == TKUI_OK)
    {
        status = tkui_label_view_set_font(control->view, font);
        if (status == TKUI_OK)
        {
            control->dragging = 0;
            control->active_valid = 0;
            control->preferred_valid = 0;
        }
    }
    return status;
}

/**
 * @brief Replaces the borrowed clipboard callback without taking ownership of context.
 * @param control Changeable controller; not NULL.
 * @param write Callback or NULL for system SDL.
 * @param context Borrowed context, NULL if write=NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; settings are saved in case of error.
 */
tkui_status tkui_sdl_label_set_clipboard(tkui_sdl_label *control,
                                         tkui_sdl_label_clipboard_write write,
                                         void *context)
{
    tkui_status status = label_check(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!write && context)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    control->write = write;
    control->clipboard_context = context;
    return TKUI_OK;
}

/**
 * @brief Applies logical focus without IMEs/timers.
 * @param control Changeable controller; not NULL.
 * @param focused 0/1, when focus is lost drag is cancelled.
 * @return OK or ARGUMENT/THREAD/PLATFORM.
 */
tkui_status tkui_sdl_label_focus(tkui_sdl_label *control, int focused)
{
    tkui_status status = label_check(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (focused != 0 && focused != 1)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    control->focused = focused;
    if (!focused)
    {
        control->dragging = 0;
    }
    return TKUI_OK;
}

/**
 * @brief Cancels local drag after capture is reset by owner.
 * @param control Changeable controller; not NULL.
 * @return OK or ARGUMENT/THREAD/PLATFORM; selection is saved.
 */
tkui_status tkui_sdl_label_cancel_pointer(tkui_sdl_label *control)
{
    tkui_status status = label_check(control);
    if (status == TKUI_OK)
    {
        control->dragging = 0;
    }
    return status;
}

/**
 * @brief Prepares the view for saved bounds without re-entering the public API.
 * @param control Borrowed active controller; not NULL, prepared=1.
 * @return Output of the preparation; the source/selection model is not changed.
 */
static tkui_status label_prepare_current(tkui_sdl_label *control)
{
    return tkui_label_view_prepare(control->view,
                                   &control->bounds,
                                   control->padding_x,
                                   control->padding_y,
                                   control->alignment,
                                   control->wrap);
}

/**
 * @brief Prepares the geometry under busy protection and publishes the parameters only on success.
 * @param control Changeable controller; not NULL.
 * @param bounds Borrowing physical boundaries; not NULL.
 * @param padding_x Non-negative horizontal indentation.
 * @param padding_y Non-negative vertical indentation.
 * @param alignment LEFT/CENTER/RIGHT of each row.
 * @param wrap NONE=0, GRAPHEME=1 or UNICODE=2 with a crash grapheme fit.
 * @return OK or stream/initiation error; previous parameters are retained on failure.
 */
tkui_status tkui_sdl_label_prepare(tkui_sdl_label *control,
                                   const tkui_core_rect *bounds,
                                   int padding_x,
                                   int padding_y,
                                   tkui_text_alignment alignment,
                                   int wrap)
{
    tkui_status status = label_check(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    control->busy = 1;
    status = tkui_label_view_prepare(control->view, bounds, padding_x, padding_y, alignment, wrap);
    control->busy = 0;
    if (status == TKUI_OK)
    {
        if (!control->prepared || memcmp(&control->bounds, bounds, sizeof(*bounds)) != 0 ||
            control->padding_x != padding_x || control->padding_y != padding_y ||
            control->alignment != alignment || control->wrap != wrap)
        {
            control->active_valid = 0;
            control->preferred_valid = 0;
        }
        control->bounds = *bounds;
        control->padding_x = padding_x;
        control->padding_y = padding_y;
        control->alignment = alignment;
        control->wrap = wrap;
        control->prepared = 1;
    }
    return status;
}

/**
 * @brief Specifies selection and only tells the owner the actual change of its boundaries.
 * @param control Changeable active controller; not NULL.
 * @param anchor The source byte graphem boundary of the fixed end.
 * @param caret The byte graphem boundary of the active end.
 * @param actions SELECTION variable storage required.
 * @return OK or ARGUMENT; error does not change selection.
 */
static tkui_status label_select(tkui_sdl_label *control,
                                size_t anchor,
                                size_t caret,
                                unsigned *actions)
{
    size_t old_anchor, old_caret;
    tkui_status status;
    tkui_label_model_selection(control->model, &old_anchor, &old_caret);
    status = tkui_label_model_select(control->model, anchor, caret);
    if (status == TKUI_OK && (anchor != old_anchor || caret != old_caret))
    {
        *actions |= TKUI_SDL_LABEL_SELECTION;
    }
    return status;
}

/**
 * @brief Copy an independent snapshot without replacing the clipboard when the selection is empty.
 * @param control Active controller under busy; not NULL.
 * @param actions Required output of COPY flag on successful write.
 * @return OK or MEMORY/provider error; source/selection is not changed.
 */
static tkui_status label_copy(tkui_sdl_label *control, unsigned *actions)
{
    size_t bytes = tkui_label_model_selected_text(control->model, NULL, 0);
    char *text;
    tkui_status status;
    if (bytes <= 1)
    {
        return TKUI_OK;
    }
    text = (char *)tkui_alloc(bytes);
    if (!text)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_label_model_selected_text(control->model, text, bytes);
    status = control->write ? control->write(control->clipboard_context, text)
                            : label_sdl_status(tkui_sdl_clipboard_set(text));
    tkui_free(text);
    if (status == TKUI_OK)
    {
        *actions |= TKUI_SDL_LABEL_COPY;
    }
    return status;
}

/**
 * @brief Copy snapshot of selection without focus, geometry or visibility requirements.
 * @param control Borrowed live UI thread controller; not NULL, out of active call.
 * @return OK or check/memory/clipboard error; model and selection are saved.
 */
tkui_status tkui_sdl_label_copy_selection(tkui_sdl_label *control)
{
    tkui_status status = label_check(control);
    unsigned actions = 0;
    if (status != TKUI_OK)
    {
        return status;
    }
    control->busy = 1;
    status = label_copy(control, &actions);
    control->busy = 0;
    return status;
}

/**
 * @brief Stores the visual side of the cart along with the observed version of the model.
 * @param control Active controller under busy; not NULL.
 * @param caret Borrowing valid cart of the current drawing; not NULL.
 * @return Returns nothing; selection is unchanged, next arrow retains affinity.
 */
static void label_remember(tkui_sdl_label *control, const tkui_text_block_caret *caret)
{
    control->active = *caret;
    control->active_revision = tkui_label_model_revision(control->model);
    tkui_label_model_selection(control->model, &control->observed_anchor, &control->observed_caret);
    control->active_valid = 1;
}

/**
 * @brief Performs keyboard step and Shift-select in general visual geometry.
 * @param control Active controller under busy; not NULL, geometry prepared by owner.
 * @param event Borrowed arrow/Home/End event; not NULL.
 * @param motion The corresponding physical block command.
 * @param actions Required HANDLED/SELECTION storage.
 * @return OK or preparation/geometry error; failure saves model.
 */
static tkui_status label_navigate(tkui_sdl_label *control,
                                  const tkui_sdl_event *event,
                                  tkui_text_block_motion motion,
                                  unsigned *actions)
{
    size_t anchor, offset;
    tkui_text_block_caret current, moved;
    tkui_text_rect geometry;
    tkui_status status;
    int vertical = motion == TKUI_TEXT_BLOCK_UP || motion == TKUI_TEXT_BLOCK_DOWN;
    int extend = (event->modifiers & TKUI_SDL_MOD_SHIFT) != 0;
    if (!control->prepared)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = label_prepare_current(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    tkui_label_model_selection(control->model, &anchor, &offset);
    if (!control->active_valid ||
        control->active_revision != tkui_label_model_revision(control->model) ||
        control->observed_anchor != anchor || control->observed_caret != offset)
    {
        tkui_text_caret source = { offset, TKUI_TEXT_DOWNSTREAM };
        status = tkui_label_view_locate(control->view, &source, &current);
        control->preferred_valid = 0;
    }
    else
    {
        current = control->active;
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    if ((event->modifiers & TKUI_SDL_MOD_CONTROL) != 0)
    {
        if (motion == TKUI_TEXT_BLOCK_LEFT || motion == TKUI_TEXT_BLOCK_RIGHT)
        {
            status = tkui_label_view_move_words(
                control->view, &current, motion == TKUI_TEXT_BLOCK_LEFT ? -1 : 1, &moved);
        }
        else
        {
            tkui_text_caret source = { motion == TKUI_TEXT_BLOCK_HOME
                                           ? 0
                                           : strlen(tkui_label_model_text(control->model)),
                                       TKUI_TEXT_DOWNSTREAM };
            status = tkui_label_view_locate(control->view, &source, &moved);
        }
    }
    else if (!extend && anchor != offset &&
             (motion == TKUI_TEXT_BLOCK_LEFT || motion == TKUI_TEXT_BLOCK_RIGHT))
    {
        tkui_text_caret source = { anchor, TKUI_TEXT_DOWNSTREAM };
        tkui_text_block_caret other;
        tkui_text_rect other_geometry;
        status = tkui_label_view_locate(control->view, &source, &other);
        if (status == TKUI_OK)
        {
            status = tkui_label_view_caret_geometry(control->view, &current, &geometry);
        }
        if (status == TKUI_OK)
        {
            status = tkui_label_view_caret_geometry(control->view, &other, &other_geometry);
        }
        if (status == TKUI_OK)
        {
            int other_before = other.line < current.line ||
                               (other.line == current.line && other_geometry.x < geometry.x);
            moved =
                (motion == TKUI_TEXT_BLOCK_LEFT ? other_before : !other_before) ? other : current;
        }
    }
    else
    {
        if (vertical && !control->preferred_valid)
        {
            status = tkui_label_view_caret_geometry(control->view, &current, &geometry);
            if (status != TKUI_OK)
            {
                return status;
            }
            control->preferred_x = geometry.x;
        }
        status =
            tkui_label_view_move(control->view, &current, motion, control->preferred_x, &moved);
    }
    if (status == TKUI_OK)
    {
        status = label_select(
            control, extend ? anchor : moved.caret.byte_offset, moved.caret.byte_offset, actions);
    }
    if (status == TKUI_OK)
    {
        label_remember(control, &moved);
        control->preferred_valid = vertical;
        control->dragging = 0;
        *actions |= TKUI_SDL_LABEL_HANDLED;
    }
    return status;
}

/**
 * @brief Highlights the word under the pointer and continues to drag through whole logical segments.
 * @param control Active prepared controller under busy; not NULL.
 * @param x Physical x surfaces, allowed outside bounds.
 * @param y Physical y surfaces, allowed outside bounds.
 * @param down 1 for initial double-click, 0 for continuation.
 * @param up 1 for final release, otherwise 0.
 * @param actions Mandatory SELECTION store; pointer is not absorbed by router.
 * @return OK or hit/word cache/geometry error; error saves selection and previous gesture.
 */
static tkui_status label_word_pointer(
    tkui_sdl_label *control, int x, int y, int down, int up, unsigned *actions)
{
    size_t first, last, anchor, offset;
    tkui_text_caret source;
    tkui_text_block_caret active;
    tkui_status status = tkui_label_view_hit_range(control->view, x, y, &first, &last);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (first != last)
    {
        status = tkui_label_model_word_range(control->model, first, &first, &last);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    if (down)
    {
        anchor = first;
        offset = last;
    }
    else if (first >= control->word_first)
    {
        anchor = control->word_first;
        offset = last;
    }
    else
    {
        anchor = control->word_last;
        offset = first;
    }
    source.byte_offset = offset;
    source.affinity = offset >= anchor ? TKUI_TEXT_UPSTREAM : TKUI_TEXT_DOWNSTREAM;
    status = tkui_label_view_locate(control->view, &source, &active);
    if (status == TKUI_OK)
    {
        status = label_select(control, anchor, offset, actions);
    }
    if (status == TKUI_OK)
    {
        if (down)
        {
            control->word_first = first;
            control->word_last = last;
            control->drag_revision = tkui_label_model_revision(control->model);
        }
        control->word_drag = 1;
        control->dragging = !up;
        control->preferred_valid = 0;
        label_remember(control, &active);
    }
    return status;
}

/**
 * @brief Applies one readonly event under destroy/reentry protection.
 * @param control Active controller under busy; not NULL.
 * @param event Borrowing SDL snapshot before returning; not NULL.
 * @param actions Mandatory reset effect stack.
 * @return OK or geometry/prepare/clipboard error; ignores other window.
 */
static tkui_status label_handle(tkui_sdl_label *control,
                                const tkui_sdl_event *event,
                                unsigned *actions)
{
    int down, moving, up;
    if (event->window != control->window)
    {
        return TKUI_OK;
    }
    if (event->type == TKUI_SDL_EVENT_HIDDEN || event->type == TKUI_SDL_EVENT_FOCUS_LOST ||
        event->type == TKUI_SDL_EVENT_CLOSE)
    {
        control->focused = 0;
        control->dragging = 0;
        return TKUI_OK;
    }
    down = event->type == TKUI_SDL_EVENT_POINTER_DOWN && event->button == TKUI_SDL_BUTTON_LEFT;
    moving = event->type == TKUI_SDL_EVENT_POINTER_MOVE && control->dragging;
    up = event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT;
    if (control->dragging && control->drag_revision != tkui_label_model_revision(control->model))
    {
        control->dragging = 0;
        moving = 0;
    }
    if (moving && !(event->buttons & TKUI_SDL_BUTTON_LEFT))
    {
        control->dragging = 0;
        return TKUI_OK;
    }
    if (down || moving || (up && control->dragging))
    {
        tkui_sdl_size size;
        tkui_text_block_caret caret;
        tkui_status status;
        int32_t x, y;
        size_t anchor, previous;
        if (!control->prepared)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        status = label_prepare_current(control);
        if (status != TKUI_OK)
        {
            return status;
        }
        status = label_sdl_status(tkui_sdl_window_size(control->window, &size));
        if (status != TKUI_OK)
        {
            return status;
        }
        if (!tkui_core_point_to_pixels(event->x,
                                       event->y,
                                       size.width,
                                       size.height,
                                       size.pixel_width,
                                       size.pixel_height,
                                       &x,
                                       &y))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        status = tkui_label_view_hit(control->view, x, y, &caret);
        if (status != TKUI_OK)
        {
            return status;
        }
        if ((down && event->clicks == 2 && !(event->modifiers & TKUI_SDL_MOD_SHIFT)) ||
            (!down && control->word_drag))
        {
            return label_word_pointer(control, x, y, down, up, actions);
        }
        tkui_label_model_selection(control->model, &anchor, &previous);
        if (down)
        {
            control->word_drag = 0;
            control->drag_anchor =
                event->modifiers & TKUI_SDL_MOD_SHIFT ? anchor : caret.caret.byte_offset;
            control->drag_revision = tkui_label_model_revision(control->model);
            control->dragging = 1;
        }
        status = label_select(control, control->drag_anchor, caret.caret.byte_offset, actions);
        if (status == TKUI_OK)
        {
            label_remember(control, &caret);
            control->preferred_valid = 0;
        }
        if (up)
        {
            control->dragging = 0;
        }
        return status;
    }
    if (!control->focused || event->type != TKUI_SDL_EVENT_KEY_DOWN ||
        (event->modifiers & (TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)))
    {
        return TKUI_OK;
    }
    if (event->modifiers & TKUI_SDL_MOD_CONTROL)
    {
        if (event->key == 'a' || event->key == 'A')
        {
            *actions |= TKUI_SDL_LABEL_HANDLED;
            control->dragging = 0;
            control->active_valid = 0;
            control->preferred_valid = 0;
            return label_select(control, 0, strlen(tkui_label_model_text(control->model)), actions);
        }
        if (event->key == 'c' || event->key == 'C' || event->key == TKUI_SDL_KEY_INSERT)
        {
            *actions |= TKUI_SDL_LABEL_HANDLED;
            return event->repeat ? TKUI_OK : label_copy(control, actions);
        }
    }
    {
        tkui_text_block_motion motion;
        int navigation = 1;
        switch (event->key)
        {
            case TKUI_SDL_KEY_LEFT:
                motion = TKUI_TEXT_BLOCK_LEFT;
                break;
            case TKUI_SDL_KEY_RIGHT:
                motion = TKUI_TEXT_BLOCK_RIGHT;
                break;
            case TKUI_SDL_KEY_UP:
                motion = TKUI_TEXT_BLOCK_UP;
                break;
            case TKUI_SDL_KEY_DOWN:
                motion = TKUI_TEXT_BLOCK_DOWN;
                break;
            case TKUI_SDL_KEY_HOME:
                motion = TKUI_TEXT_BLOCK_HOME;
                break;
            case TKUI_SDL_KEY_END:
                motion = TKUI_TEXT_BLOCK_END;
                break;
            default:
                /* Do not use negative values outside the command list. */
                motion = TKUI_TEXT_BLOCK_LEFT;
                navigation = 0;
                break;
        }
        if (navigation && (!(event->modifiers & TKUI_SDL_MOD_CONTROL) ||
                           motion == TKUI_TEXT_BLOCK_HOME || motion == TKUI_TEXT_BLOCK_END ||
                           motion == TKUI_TEXT_BLOCK_LEFT || motion == TKUI_TEXT_BLOCK_RIGHT))
        {
            return label_navigate(control, event, motion, actions);
        }
    }
    if (event->key == TKUI_SDL_KEY_ESCAPE)
    {
        size_t anchor, caret;
        tkui_status status;
        tkui_label_model_selection(control->model, &anchor, &caret);
        *actions |= TKUI_SDL_LABEL_HANDLED;
        control->dragging = 0;
        status = label_select(control, caret, caret, actions);
        if (status == TKUI_OK && control->active_valid &&
            control->active.caret.byte_offset == caret &&
            control->active_revision == tkui_label_model_revision(control->model))
        {
            label_remember(control, &control->active);
        }
        control->preferred_valid = 0;
        return status;
    }
    return TKUI_OK;
}

/**
 * @brief Runs one SDL event with a guaranteed busy-release on any result.
 * @param control Changeable controller; not NULL.
 * @param event Borrowed snapshot; not NULL.
 * @param actions Mandatory reset output of effects.
 * @return OK or argument/stream/input/clipboard error.
 */
tkui_status tkui_sdl_label_handle(tkui_sdl_label *control,
                                  const tkui_sdl_event *event,
                                  unsigned *actions)
{
    tkui_status status;
    if (!actions)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *actions = 0;
    if (!event)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = label_check(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    control->busy = 1;
    status = label_handle(control, event, actions);
    control->busy = 0;
    return status;
}

/**
 * @brief Updates the selection-cache and draws the label without child window/IME/timers.
 * @param control Changeable prepared controller; not NULL.
 * @param surface A changeable framebuffer; not NULL.
 * @param colors Borrowing allowed RGB; not NULL.
 * @return OK or flow/prepare/draw error; re-entry rejected.
 */
tkui_status tkui_sdl_label_draw(tkui_sdl_label *control,
                                tkui_raster_surface *surface,
                                const tkui_label_view_colors *colors)
{
    tkui_status status = label_check(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!control->prepared)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    control->busy = 1;
    status = label_prepare_current(control);
    if (status == TKUI_OK)
    {
        status = tkui_label_view_draw(control->view, surface, colors, control->focused);
    }
    control->busy = 0;
    return status;
}
