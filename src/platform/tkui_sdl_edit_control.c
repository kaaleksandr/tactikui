/** @file tkui_sdl_edit_control.c @brief Collaboration of the common editor and SDL without HWND EDIT. */
#include "tkui_sdl_edit_control.h"
#include "../core/tkui_hit.h"
#include "../core/tkui_caret.h"
#include <limits.h>
#include <string.h>

/** @brief The unit of active mouse selection of the single-line editor. */
typedef enum edit_drag_mode
{
    EDIT_DRAG_NONE,
    EDIT_DRAG_GRAPHEME,
    EDIT_DRAG_WORD
} edit_drag_mode;

/** @brief Owner of borrowings and two views; projection is used only for the unfinished IME. */
struct tkui_sdl_edit_control
{
    tkui_sdl_window *window;
    tkui_edit_model *model, *projection;
    tkui_text_font *font;
    tkui_sdl_edit *editor;
    tkui_sdl_edit_session *session;
    tkui_edit_view *view, *projection_view;
    char *placeholder;
    tkui_text_layout *placeholder_layout;
    tkui_text_placement placeholder_placement;
    tkui_edit_preedit_range preedit_range;
    tkui_core_rect bounds;
    tkui_text_alignment alignment;
    int padding_x, padding_y, caret_width, focused, prepared, projection_dirty;
    edit_drag_mode drag_mode;
    tkui_edit_word_span drag_word;
    uint64_t drag_revision;
    float drag_x; /**< The last processed coordinate in units of the SDL window. */
    int placeholder_dirty, placeholder_width;
    int active_finish; /**< Guard finish; log is stored in state.edit. */
    int font_busy;     /**< Guard life view during font-prep, independent of finish. */
    tkui_caret_clock caret_clock;
    int caret_restart;
    /* Pending borrows model/projection/editor/session/placeholder, owns only view/layout. */
    struct tkui_sdl_edit_control *pending_font;
};

/**
 * @brief Connects the common carriage clock to the SDL editor focus, policy, and reset.
 * @param control The changeable controller is either NULL.
 * @param now Monotonic ms modulo 2^32, no full turn between calls.
 * @param interval Half-period ms; 0 disables flashing without hiding the active cart.
 * @param enabled Efficient field accessibility.
 * @param visible Effective field visibility.
 * @param delay Mandatory exit to the next phase, 0 cancels the owner's timer.
 * @return Visibility 0/1; no memory allocated, no window and model changes.
 */
int tkui_sdl_edit_control_caret(tkui_sdl_edit_control *control,
                                uint32_t now,
                                uint32_t interval,
                                int enabled,
                                int visible,
                                uint32_t *delay)
{
    int result;
    if (!control)
    {
        if (delay)
        {
            *delay = 0;
        }
        return 0;
    }
    result = tkui_caret_sample(&control->caret_clock,
                               now,
                               control->focused && enabled && visible,
                               interval,
                               control->caret_restart,
                               delay);
    if (delay)
    {
        control->caret_restart = 0;
    }
    return result;
}

/**
 * @brief Calculates the available horizontal width for an independent tooltip.
 * @param control Borrowed controller with checked bounds; not NULL.
 * @return The non-negative width in physical pixels, or INT_MAX before the first prepare.
 */
static int control_placeholder_width(const tkui_sdl_edit_control *control)
{
    int64_t width, padding;
    if (!control->prepared)
    {
        return INT_MAX;
    }
    width = (int64_t)control->bounds.right - control->bounds.left;
    padding = control->padding_x < width / 2 ? control->padding_x : width / 2;
    return (int)(width - 2 * padding);
}

/**
 * @brief Only changes the tooltip after the new row and layout are prepared.
 * @param control Changeable controller outside pending font; not NULL.
 * @param text Copyable single-line UTF-8 with zero up to 65536 bytes; not NULL.
 * @return OK or error with saving the previous hint; the original model is not changed.
 */
tkui_status tkui_sdl_edit_control_set_placeholder(tkui_sdl_edit_control *control, const char *text)
{
    tkui_text_layout *layout = NULL;
    tkui_text_status status;
    char *copy = NULL;
    size_t bytes = 0;
    int width, truncated;
    if (!control || !text || control->pending_font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    while (bytes <= 65536 && text[bytes])
    {
        ++bytes;
    }
    if (bytes > 65536)
    {
        return TKUI_ERROR_FORMAT;
    }
    width = control_placeholder_width(control);
    if (bytes)
    {
        copy = (char *)tkui_alloc(bytes + 1);
        if (!copy)
        {
            return TKUI_ERROR_MEMORY;
        }
        memcpy(copy, text, bytes + 1);
        status = tkui_text_layout_create_ellipsized(
            control->font, copy, TKUI_TEXT_AUTO, width, &layout, &truncated);
        if (status != TKUI_TEXT_OK)
        {
            tkui_free(copy);
            return status == TKUI_TEXT_MEMORY
                       ? TKUI_ERROR_MEMORY
                       : (status == TKUI_TEXT_ARGUMENT ? TKUI_ERROR_ARGUMENT : TKUI_ERROR_FORMAT);
        }
    }
    tkui_free(control->placeholder);
    tkui_text_layout_destroy(control->placeholder_layout);
    control->placeholder = copy;
    control->placeholder_layout = layout;
    control->placeholder_width = width;
    control->placeholder_dirty = 0;
    return TKUI_OK;
}

/**
 * @brief Returns a non-proprietary hint without overriding the value.
 * @param control Borrowed controller or NULL.
 * @return UTF-8 until set_placeholder/destroy, empty string without hint or NULL if NULL control.
 */
const char *tkui_sdl_edit_control_placeholder(const tkui_sdl_edit_control *control)
{
    return control ? (control->placeholder ? control->placeholder : "") : NULL;
}

/**
 * @brief Releases the read-only composition, preserving the source model and its view.
 * @param control Changeable controller; not NULL.
 * @return Returns nothing; projection/view becomes NULL.
 */
static void control_clear_projection(tkui_sdl_edit_control *control)
{
    tkui_edit_view_destroy(control->projection_view);
    tkui_edit_model_destroy(control->projection);
    control->projection_view = NULL;
    control->projection = NULL;
}

/**
 * @brief Atomically replaces the compositional view after changing preedit.
 * @param control Controller is changing; not NULL, adapter events have already been processed.
 * @return OK or memory/model error; old snapshot is saved for retry but not drawn.
 */
static tkui_status control_project(tkui_sdl_edit_control *control)
{
    tkui_edit_model *projection = NULL;
    tkui_edit_view *view = NULL;
    tkui_edit_preedit_range range;
    int start, length;
    const char *preedit;
    tkui_status status;
    if (!control->projection_dirty)
    {
        return TKUI_OK;
    }
    preedit = tkui_sdl_edit_preedit(control->editor, &start, &length);
    if (!*preedit)
    {
        control_clear_projection(control);
        control->projection_dirty = 0;
        return TKUI_OK;
    }
    status = tkui_edit_model_project_preedit(
        control->model, preedit, start, length, &projection, &range);
    if (status == TKUI_OK)
    {
        status = tkui_edit_view_create(projection, control->font, &view);
    }
    if (status != TKUI_OK)
    {
        tkui_edit_model_destroy(projection);
        return status;
    }
    control_clear_projection(control);
    control->projection = projection;
    control->projection_view = view;
    control->preedit_range = range;
    control->projection_dirty = 0;
    return TKUI_OK;
}

/**
 * @brief Creates a view, adapter, and session in order to clear the partial result.
 * @param window Borrowed SDL window; not NULL.
 * @param model Borrowed model; not NULL.
 * @param font Borrowed font; not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or error; the source objects remain with the caller.
 */
tkui_status tkui_sdl_edit_control_create(tkui_sdl_window *window,
                                         tkui_edit_model *model,
                                         tkui_text_font *font,
                                         tkui_sdl_edit_control **result)
{
    tkui_sdl_edit_control *control;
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
    control = (tkui_sdl_edit_control *)tkui_alloc(sizeof(*control));
    if (!control)
    {
        return TKUI_ERROR_MEMORY;
    }
    control->window = window;
    control->model = model;
    control->font = font;
    control->caret_width = 1;
    status = tkui_edit_view_create(model, font, &control->view);
    if (status == TKUI_OK)
    {
        status = tkui_sdl_edit_create(model, &control->editor);
    }
    if (status == TKUI_OK)
    {
        status = tkui_sdl_edit_session_create(window, control->editor, &control->session);
    }
    if (status != TKUI_OK)
    {
        tkui_edit_view_destroy(control->view);
        tkui_sdl_edit_destroy(control->editor);
        tkui_free(control);
        return status;
    }
    *result = control;
    return TKUI_OK;
}

/**
 * @brief Quits the session before releasing the view/adapter and borrowed owner resources.
 * @param control The controller to pass is either NULL.
 * @return OK or stop error; controller saved on error, pending font discarded.
 */
tkui_status tkui_sdl_edit_control_destroy(tkui_sdl_edit_control *control)
{
    tkui_status status;
    if (!control)
    {
        return TKUI_OK;
    }
    if (control->active_finish || control->font_busy)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_sdl_edit_control_discard_font(control);
    status = tkui_sdl_edit_session_destroy(control->session);
    if (status != TKUI_OK)
    {
        return status;
    }
    control_clear_projection(control);
    tkui_edit_view_destroy(control->view);
    tkui_free(control->placeholder);
    tkui_text_layout_destroy(control->placeholder_layout);
    tkui_sdl_edit_destroy(control->editor);
    tkui_free(control);
    return TKUI_OK;
}

/**
 * @brief Returns the borrowed adapter for setting the clipboard.
 * @param control Borrowed controller or NULL.
 * @return Adapter to destroy or NULL.
 */
tkui_sdl_edit *tkui_sdl_edit_control_editor(tkui_sdl_edit_control *control)
{
    return control ? control->editor : NULL;
}

/**
 * @brief Applies owner-enabled focus, disabling IME for read-only.
 * @param control Changeable controller outside pending font; not NULL.
 * @param focused A non-zero value allows input to the current active window component.
 * @return OK or session error; if focus is lost drag/composition is removed.
 */
tkui_status tkui_sdl_edit_control_focus(tkui_sdl_edit_control *control, int focused)
{
    tkui_status status;
    if (!control || control->pending_font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_sdl_edit_session_focus(control->session,
                                         focused && !tkui_edit_model_is_read_only(control->model));
    if (status != TKUI_OK)
    {
        return status;
    }
    if (control->focused != (focused != 0))
    {
        control->caret_restart = 1;
    }
    control->focused = focused != 0;
    if (!focused || tkui_edit_model_is_read_only(control->model))
    {
        control->projection_dirty = 1;
    }
    if (!focused)
    {
        /* Focus is given after clicking, including for highlighting in the read-only field. */
        control->drag_mode = EDIT_DRAG_NONE;
    }
    return TKUI_OK;
}

/**
 * @brief Negotiates IME and holds the controller for the time of the explicitly requested UTF-8 finish.
 * @param control Changeable controller outside pending font; not NULL.
 * @param source Borrowed source of the same model before returning all callbacks; not NULL.
 * @param reason ENTER or FOCUS_LOST until IME stops.
 * @param enabled Effective accessibility, including parents.
 * @param visible Effective visibility, including parents.
 * @return OK or common code of finish/ARGUMENT; direct destruction in callback is postponed by the owner.
 */
tkui_status tkui_sdl_edit_control_finish(tkui_sdl_edit_control *control,
                                         const tkui_field_edit_utf8_source *source,
                                         tkui_edit_finish_reason reason,
                                         int enabled,
                                         int visible)
{
    tkui_status status;
    int start, length;
    if (!control || control->pending_font || control->active_finish || !source || !source->state ||
        source->state->dead || source->model != control->model)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    source->state->edit.composing = *tkui_sdl_edit_preedit(control->editor, &start, &length) != 0;
    control->active_finish = 1;
    status = tkui_field_edit_finish_utf8(source, reason, enabled, visible);
    control->active_finish = 0;
    return status;
}

/**
 * @brief Cancels the incomplete composition before the policy/value is overwritten by software.
 * @param control Changeable controller outside pending font; not NULL.
 * @return OK or session error; no change in model state.
 */
tkui_status tkui_sdl_edit_control_refresh(tkui_sdl_edit_control *control)
{
    tkui_status status;
    if (!control || control->pending_font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_sdl_edit_session_focus(control->session, 0);
    if (status == TKUI_OK)
    {
        control->projection_dirty = 1;
        control->drag_mode = EDIT_DRAG_NONE;
        control->caret_restart = 1;
        status = tkui_sdl_edit_control_focus(control, control->focused);
    }
    return status;
}

/**
 * @brief Disables value, composition and tooltip when changing font/fallback string.
 * @param control Changeable controller outside pending font; not NULL.
 * @param font Borrowed new font; not NULL.
 * @return OK or ARGUMENT without changing the settings.
 */
tkui_status tkui_sdl_edit_control_set_font(tkui_sdl_edit_control *control, tkui_text_font *font)
{
    if (!control || !font || control->pending_font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    control->font = font;
    tkui_edit_view_set_font(control->view, font);
    control->placeholder_dirty = 1;
    if (control->projection_view)
    {
        tkui_edit_view_set_font(control->projection_view, font);
    }
    return TKUI_OK;
}

/**
 * @brief Prepares both geometry, independent IME cart and physical area candidates.
 * @param control Changeable controller; not NULL.
 * @param bounds Borrowing ordered physical bounds with sizes up to INT_MAX; not NULL.
 * @param padding_x Non-negative physical padding X.
 * @param padding_y Non-negative physical padding Y.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param caret_width The physical thickness of the cart from 1 to 32767.
 * @param synchronize A non-zero value updates the SDK IME area, zero only prepares CPU resources.
 * @return OK or error before drawing; the original committed input is not rolled back.
 */
static tkui_status control_prepare(tkui_sdl_edit_control *control,
                                   const tkui_core_rect *bounds,
                                   int padding_x,
                                   int padding_y,
                                   tkui_text_alignment alignment,
                                   int caret_width,
                                   int synchronize)
{
    tkui_edit_view *display;
    tkui_text_placement placement;
    tkui_core_rect caret;
    tkui_sdl_rect area;
    tkui_status status;
    if (!control || !bounds || bounds->right < bounds->left || bounds->bottom < bounds->top ||
        (int64_t)bounds->right - bounds->left > INT_MAX ||
        (int64_t)bounds->bottom - bounds->top > INT_MAX || padding_x < 0 || padding_y < 0 ||
        alignment < TKUI_TEXT_ALIGN_LEFT || alignment > TKUI_TEXT_ALIGN_RIGHT || caret_width < 1 ||
        caret_width > 32767)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    control->bounds = *bounds;
    control->padding_x = padding_x;
    control->padding_y = padding_y;
    control->alignment = alignment;
    control->caret_width = caret_width;
    tkui_edit_view_set_caret_width(control->view, caret_width);
    status = tkui_edit_view_prepare(
        control->view, bounds, padding_x, padding_y, alignment, control->focused);
    if (status != TKUI_OK)
    {
        return status;
    }
    status = control_project(control);
    if (status != TKUI_OK)
    {
        return status;
    }
    display = control->projection_view ? control->projection_view : control->view;
    if (control->projection_view)
    {
        tkui_text_caret cursor = { control->preedit_range.cursor, TKUI_TEXT_DOWNSTREAM };
        tkui_edit_view_set_caret_width(display, caret_width);
        status = tkui_edit_view_prepare(display, bounds, padding_x, padding_y, alignment, 0);
        if (status == TKUI_OK)
        {
            status = tkui_edit_view_set_caret_override(display, &cursor);
        }
        if (status == TKUI_OK)
        {
            status = tkui_edit_view_prepare(display, bounds, padding_x, padding_y, alignment, 1);
        }
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    tkui_edit_view_geometry(display, &placement, &caret);
    area.x = placement.clip.left;
    area.y = placement.clip.top;
    area.width = placement.clip.right - placement.clip.left;
    area.height = placement.clip.bottom - placement.clip.top;
    if (!control->projection_view && !*tkui_edit_model_text(control->model) && control->placeholder)
    {
        tkui_text_layout *created = NULL;
        tkui_text_placement hint;
        int width = area.width;
        int truncated;
        tkui_text_status text_status;
        if (control->placeholder_dirty || width != control->placeholder_width)
        {
            text_status = tkui_text_layout_create_ellipsized(
                control->font, control->placeholder, TKUI_TEXT_AUTO, width, &created, &truncated);
            if (text_status != TKUI_TEXT_OK)
            {
                return text_status == TKUI_TEXT_MEMORY ? TKUI_ERROR_MEMORY : TKUI_ERROR_FORMAT;
            }
        }
        text_status = tkui_text_place_line(created ? created : control->placeholder_layout,
                                           bounds,
                                           padding_x,
                                           padding_y,
                                           alignment,
                                           &hint);
        if (text_status != TKUI_TEXT_OK)
        {
            tkui_text_layout_destroy(created);
            return TKUI_ERROR_FORMAT;
        }
        if (created)
        {
            tkui_text_layout_destroy(control->placeholder_layout);
            control->placeholder_layout = created;
        }
        control->placeholder_placement = hint;
        control->placeholder_width = width;
        control->placeholder_dirty = 0;
    }
    status =
        synchronize ? tkui_sdl_edit_session_area(control->session, &area, caret.left) : TKUI_OK;
    if (status == TKUI_OK)
    {
        control->prepared = 1;
    }
    return status;
}

/**
 * @brief Prepares the current resources and updates the IME area; the pending font remains non-public.
 * @param control Borrowed live UI thread controller; not NULL.
 * @param bounds Borrowing physical boundaries of the element; not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param caret_width The width of the cart is 1..32767 physical pixels.
 * @return OK or preparation/SDK error; pixels do not change.
 */
tkui_status tkui_sdl_edit_control_prepare(tkui_sdl_edit_control *control,
                                          const tkui_core_rect *bounds,
                                          int padding_x,
                                          int padding_y,
                                          tkui_text_alignment alignment,
                                          int caret_width)
{
    if (control && control->font_busy)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return control_prepare(control, bounds, padding_x, padding_y, alignment, caret_width, 1);
}

/**
 * @brief Checks the UI thread before accessing the controller's font transaction.
 * @return OK or THREAD/PLATFORM; does not read the controller state.
 */
static tkui_status control_font_thread_status(void)
{
    tkui_sdl_status status = tkui_sdl_check_thread();
    return status == TKUI_SDL_OK       ? TKUI_OK
           : status == TKUI_SDL_THREAD ? TKUI_ERROR_THREAD
                                       : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Reconcile current value/preedit to saved geometry before font transaction.
 * @param control Borrowed already prepared UI controller without pending; not NULL.
 * @return OK or validation/text/SDK error; current session is not restarted.
 */
tkui_status tkui_sdl_edit_control_prepare_current(tkui_sdl_edit_control *control)
{
    tkui_status status = control_font_thread_status();
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!control || !control->prepared || control->pending_font || control->font_busy)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return tkui_sdl_edit_control_prepare(control,
                                         &control->bounds,
                                         control->padding_x,
                                         control->padding_y,
                                         control->alignment,
                                         control->caret_width);
}

/**
 * @brief Discards only the independent view/layout of the new font transaction.
 * @param control Borrowed UI thread controller or NULL; no active stage/prepare.
 * @return Returns nothing; font/model/IME and current resources remain with the owners.
 */
void tkui_sdl_edit_control_discard_font(tkui_sdl_edit_control *control)
{
    if (control_font_thread_status() != TKUI_OK)
    {
        return;
    }
    if (control && control->pending_font && !control->font_busy)
    {
        tkui_sdl_edit_control *pending = control->pending_font;
        tkui_edit_view_destroy(pending->view);
        tkui_edit_view_destroy(pending->projection_view);
        tkui_text_layout_destroy(pending->placeholder_layout);
        tkui_free(pending);
        control->pending_font = NULL;
    }
}

/**
 * @brief Prepares a new font/view on the current model/IME without changing the current drawing.
 * @param control Prepared UI thread controller without dirty projection/pending; not NULL.
 * @param font New borrowed font before discard or subsequent replacement after commit; not NULL.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM/shaping error; IME session does not change area.
 */
tkui_status tkui_sdl_edit_control_stage_font(tkui_sdl_edit_control *control, tkui_text_font *font)
{
    tkui_sdl_edit_control *pending;
    tkui_status status = control_font_thread_status();
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!control || !font || !control->prepared || control->projection_dirty ||
        control->pending_font || control->font_busy)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    pending = (tkui_sdl_edit_control *)tkui_alloc(sizeof(*pending));
    if (!pending)
    {
        return TKUI_ERROR_MEMORY;
    }
    *pending = *control;
    pending->font = font;
    pending->view = NULL;
    pending->projection_view = NULL;
    pending->placeholder_layout = NULL;
    pending->placeholder_dirty = 1;
    control->pending_font = pending;
    control->font_busy = 1;
    status = tkui_edit_view_create(control->model, font, &pending->view);
    if (status == TKUI_OK && control->projection)
    {
        status = tkui_edit_view_create(control->projection, font, &pending->projection_view);
    }
    if (status == TKUI_OK)
    {
        status = control_prepare(pending,
                                 &control->bounds,
                                 control->padding_x,
                                 control->padding_y,
                                 control->alignment,
                                 control->caret_width,
                                 0);
    }
    control->font_busy = 0;
    if (status != TKUI_OK)
    {
        tkui_sdl_edit_control_discard_font(control);
    }
    return status;
}

/**
 * @brief Places pending resources after recalculating the tree geometry without calling SDL.
 * @param control Controller with successfully staged font; not NULL, model/IME not changed.
 * @param bounds New physical boundaries of the element; not NULL.
 * @param padding_x Non-negative horizontal indentation in pixels.
 * @param padding_y A non-negative vertical offset in pixels.
 * @param alignment LEFT/CENTER/RIGHT.
 * @param caret_width The width of the cart is 1..32767 physical pixels.
 * @return OK or error; current resources/SDK area remains the same, pending can be discarded.
 */
tkui_status tkui_sdl_edit_control_prepare_staged(tkui_sdl_edit_control *control,
                                                 const tkui_core_rect *bounds,
                                                 int padding_x,
                                                 int padding_y,
                                                 tkui_text_alignment alignment,
                                                 int caret_width)
{
    tkui_status status = control_font_thread_status();
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!control || !control->pending_font || control->font_busy)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    control->font_busy = 1;
    status = control_prepare(
        control->pending_font, bounds, padding_x, padding_y, alignment, caret_width, 0);
    control->font_busy = 0;
    return status;
}

/**
 * @brief Publishes prepared view/layout without allocations and IME/model changes.
 * @param control Controller with or without allowed pending resources; not NULL.
 * @return Returns nothing; the old font can be released after return.
 * @note The next regular prepare synchronizes the IME area before processing the input/output frame.
 */
void tkui_sdl_edit_control_commit_font(tkui_sdl_edit_control *control)
{
    if (control_font_thread_status() != TKUI_OK)
    {
        return;
    }
    if (control && control->pending_font && !control->font_busy)
    {
        tkui_sdl_edit_control *pending = control->pending_font;
        tkui_edit_view_destroy(control->view);
        tkui_edit_view_destroy(control->projection_view);
        tkui_text_layout_destroy(control->placeholder_layout);
        control->font = pending->font;
        control->view = pending->view;
        control->projection_view = pending->projection_view;
        control->placeholder_layout = pending->placeholder_layout;
        control->placeholder_placement = pending->placeholder_placement;
        control->placeholder_width = pending->placeholder_width;
        control->placeholder_dirty = pending->placeholder_dirty;
        control->bounds = pending->bounds;
        control->padding_x = pending->padding_x;
        control->padding_y = pending->padding_y;
        control->alignment = pending->alignment;
        control->caret_width = pending->caret_width;
        control->prepared = pending->prepared;
        control->drag_mode = EDIT_DRAG_NONE;
        control->caret_restart = 1;
        control->pending_font = NULL;
        tkui_free(pending);
    }
}

/**
 * @brief Updates and draws the value, IME, or independent tooltip in the common raster surface.
 * @param control Changeable controller after prepare; not NULL.
 * @param surface Borrowed variable framebuffer from dirty clip; not NULL.
 * @param colors Borrowing value colors and help hints of the enabled state/theme; not NULL.
 * @param caret_visible A non-zero value shows the focused editor cart.
 * @return OK or error; preparation is done to the first pixel.
 */
tkui_status tkui_sdl_edit_control_draw(tkui_sdl_edit_control *control,
                                       tkui_raster_surface *surface,
                                       const tkui_sdl_edit_colors *colors,
                                       int caret_visible)
{
    tkui_edit_view *display;
    unsigned flags;
    tkui_status status;
    if (!control || !control->prepared || !colors)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    status = tkui_sdl_edit_control_prepare(control,
                                           &control->bounds,
                                           control->padding_x,
                                           control->padding_y,
                                           control->alignment,
                                           control->caret_width);
    if (status != TKUI_OK)
    {
        return status;
    }
    display = control->projection_view ? control->projection_view : control->view;
    flags = control->focused ? TKUI_EDIT_VIEW_FOCUSED : 0;
    if (caret_visible)
    {
        flags |= TKUI_EDIT_VIEW_CARET;
    }
    if (!control->projection_view && !*tkui_edit_model_text(control->model) && control->placeholder)
    {
        if (tkui_text_draw_placed(control->placeholder_layout,
                                  surface,
                                  &control->placeholder_placement,
                                  colors->placeholder) != TKUI_TEXT_OK)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    status = tkui_edit_view_draw(display, surface, &colors->value, flags);
    if (status == TKUI_OK && control->projection_view)
    {
        status = tkui_edit_view_draw_preedit(display,
                                             surface,
                                             control->preedit_range.first,
                                             control->preedit_range.last,
                                             control->caret_width,
                                             colors->value.text);
    }
    return status;
}

/**
 * @brief Cancels the composition by gesture, leaving the committed model unchanged.
 * @param control Changeable controller; not NULL.
 * @param actions Mandatory output of undo effects, combined with gesture effects.
 * @return OK or SDL error; if failed, the gesture does not change the selection.
 */
static tkui_status control_cancel_preedit(tkui_sdl_edit_control *control, unsigned *actions)
{
    tkui_sdl_event escape = { 0 };
    escape.type = TKUI_SDL_EVENT_KEY_DOWN;
    escape.window = control->window;
    escape.key = TKUI_SDL_KEY_ESCAPE;
    control->projection_dirty = 1;
    return tkui_sdl_edit_session_handle(control->session, &escape, actions);
}

/**
 * @brief Places the cart or continues the mouse selection in the units of the initial click.
 * @param control A live prepared controller, not NULL.
 * @param event Borrowing left click, move or release of the current gesture, not NULL.
 * @param composing A non-zero value requires the unfinished IME composition to be cancelled.
 * @param actions Mandatory effect stack for the window owner.
 * @return OK or SDL, geometry or model error. Release always ends the gesture.
 */
static tkui_status control_pointer(tkui_sdl_edit_control *control,
                                   const tkui_sdl_event *event,
                                   int composing,
                                   unsigned *actions)
{
    int down = event->type == TKUI_SDL_EVENT_POINTER_DOWN;
    int up = event->type == TKUI_SDL_EVENT_POINTER_UP;
    int shift = (event->modifiers & TKUI_SDL_MOD_SHIFT) != 0;
    int whole_line = down && !shift && event->clicks >= 3;
    edit_drag_mode mode = control->drag_mode;
    tkui_sdl_size size;
    int x, y;
    tkui_status status;
    if (down || up)
    {
        control->drag_mode = EDIT_DRAG_NONE;
    }
    if (down)
    {
        mode = !shift && event->clicks >= 2 ? EDIT_DRAG_WORD : EDIT_DRAG_GRAPHEME;
    }
    else if (control->drag_revision != tkui_edit_model_revision(control->model) ||
             (!up && !(event->buttons & TKUI_SDL_BUTTON_LEFT)))
    {
        /* Replacement of text or loss of the button unlinks to the source word. */
        control->drag_mode = EDIT_DRAG_NONE;
        return TKUI_OK;
    }
    else if (event->x == control->drag_x)
    {
        /* After scrolling, vertical movement or release saves the selected word. */
        return TKUI_OK;
    }
    if (composing)
    {
        status = control_cancel_preedit(control, actions);
        if (status != TKUI_OK)
        {
            return status;
        }
        /* The push remains available to the router for focus and capture. */
        *actions &= ~TKUI_SDL_EDIT_HANDLED;
    }
    if (tkui_sdl_window_size(control->window, &size) != TKUI_SDL_OK)
    {
        return TKUI_ERROR_PLATFORM;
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
    if (mode == EDIT_DRAG_WORD)
    {
        status = tkui_edit_view_hit_span(
            control->view, x, whole_line, down ? NULL : &control->drag_word);
        if (down && status == TKUI_OK)
        {
            tkui_edit_model_selection(
                control->model, &control->drag_word.first, &control->drag_word.last);
        }
    }
    else
    {
        status = tkui_edit_view_hit(control->view, x, !down || shift);
    }
    if (status == TKUI_OK)
    {
        control->drag_mode = up || whole_line ? EDIT_DRAG_NONE : mode;
        control->drag_revision = tkui_edit_model_revision(control->model);
        control->drag_x = event->x;
        control->caret_restart = 1;
        *actions |= TKUI_SDL_EDIT_SELECTION;
    }
    return status;
}

/**
 * @brief Reconciliates the forwarded event with the view/session without calling user callbacks.
 * @param control Changeable prepared controller outside pending font; not NULL.
 * @param event Borrowing window event; not NULL.
 * @param actions Required output bits TKUI_SDL_EDIT_*.
 * @return OK or error; the committed model is changed until the next drawing.
 */
tkui_status tkui_sdl_edit_control_handle(tkui_sdl_edit_control *control,
                                         const tkui_sdl_event *event,
                                         unsigned *actions)
{
    const char *preedit;
    int start, length, down, up;
    tkui_status status;
    if (!actions)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *actions = 0;
    if (!control || !event || !control->prepared || control->pending_font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (event->window != control->window)
    {
        return TKUI_OK;
    }
    preedit = tkui_sdl_edit_preedit(control->editor, &start, &length);
    down = event->type == TKUI_SDL_EVENT_POINTER_DOWN && event->button == TKUI_SDL_BUTTON_LEFT;
    up = event->type == TKUI_SDL_EVENT_POINTER_UP && event->button == TKUI_SDL_BUTTON_LEFT;
    if (down || (control->drag_mode != EDIT_DRAG_NONE &&
                 (event->type == TKUI_SDL_EVENT_POINTER_MOVE || up)))
    {
        return control_pointer(control, event, *preedit != 0, actions);
    }
    if (control->focused && !*preedit && event->type == TKUI_SDL_EVENT_KEY_DOWN &&
        (event->key == TKUI_SDL_KEY_LEFT || event->key == TKUI_SDL_KEY_RIGHT) &&
        !(event->modifiers & (TKUI_SDL_MOD_CONTROL | TKUI_SDL_MOD_ALT | TKUI_SDL_MOD_SUPER)))
    {
        status = tkui_edit_view_move(control->view,
                                     event->key == TKUI_SDL_KEY_LEFT ? -1 : 1,
                                     (event->modifiers & TKUI_SDL_MOD_SHIFT) != 0);
        if (status != TKUI_OK)
        {
            return status;
        }
        *actions = TKUI_SDL_EDIT_HANDLED | TKUI_SDL_EDIT_SELECTION;
        control->caret_restart = 1;
        return TKUI_OK;
    }
    if (control->focused && tkui_edit_model_is_read_only(control->model) &&
        (event->type == TKUI_SDL_EVENT_KEY_DOWN || event->type == TKUI_SDL_EVENT_KEY_UP))
    {
        status = tkui_sdl_edit_handle(control->editor, event, actions);
    }
    else
    {
        status = tkui_sdl_edit_session_handle(control->session, event, actions);
    }
    if (*actions & (TKUI_SDL_EDIT_TEXT | TKUI_SDL_EDIT_SELECTION | TKUI_SDL_EDIT_PREEDIT))
    {
        control->projection_dirty = 1;
        control->caret_restart = 1;
    }
    if (event->type == TKUI_SDL_EVENT_FOCUS_LOST || event->type == TKUI_SDL_EVENT_HIDDEN ||
        event->type == TKUI_SDL_EVENT_CLOSE)
    {
        control->focused = 0;
        control->drag_mode = EDIT_DRAG_NONE;
    }
    return status;
}

/**
 * @brief Removes local drag after the router owner cancels capture.
 * @param control The changeable controller is either NULL.
 * @return Returns nothing; text and selection are preserved.
 */
void tkui_sdl_edit_control_cancel_pointer(tkui_sdl_edit_control *control)
{
    if (control)
    {
        control->drag_mode = EDIT_DRAG_NONE;
    }
}

/**
 * @brief Allows TEXT to search read-only lists without a cart and edit the model.
 * @param control A live controller outside pending font, not NULL; owns a shared IME session.
 * @param enabled A non-zero value passes the input of this session, a zero releases it.
 * @return OK or error; the caller processes TEXT/COMPOSITION itself.
 */
tkui_status tkui_sdl_edit_control_search_focus(tkui_sdl_edit_control *control, int enabled)
{
    if (!control || control->pending_font)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return tkui_sdl_edit_session_focus(control->session, enabled);
}
