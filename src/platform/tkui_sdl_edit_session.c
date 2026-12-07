/** @file tkui_sdl_edit_session.c @brief Ownership of the IME window and the composition editor lifecycle. */
#include "tkui_sdl_edit_session.h"

/** @brief The UI thread register excludes the simultaneous ownership of the input of one window. */
struct tkui_sdl_edit_session
{
    tkui_sdl_window *window;
    tkui_sdl_edit *editor;
    struct tkui_sdl_edit_session *next;
    tkui_sdl_rect area;
    int cursor_x, has_area, active;
};

/** @brief The registry is changed only after the window service checks the UI thread. */
static tkui_sdl_edit_session *sessions;

/**
 * @brief Converts the window service status to the general status.
 * @param status The result of an SDL service operation.
 * @return The corresponding status; an uninitialized service means PLATFORM.
 */
static tkui_status session_status(tkui_sdl_status status)
{
    if (status == TKUI_SDL_OK)
    {
        return TKUI_OK;
    }
    if (status == TKUI_SDL_ARGUMENT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (status == TKUI_SDL_THREAD)
    {
        return TKUI_ERROR_THREAD;
    }
    return TKUI_ERROR_PLATFORM;
}

/**
 * @brief Checks the live window and stream without changing the focus or queue.
 * @param session Borrowed session or NULL.
 * @return OK or argument/stream/platform error.
 */
static tkui_status session_check(const tkui_sdl_edit_session *session)
{
    int visible, focused;
    if (!session)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    return session_status(tkui_sdl_window_input_state(session->window, &visible, &focused));
}

/**
 * @brief Creates an inactive editor or self-search session.
 * @param window Borrowed window; not NULL.
 * @param editor Borrowed unique handler or NULL for search without editor.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT, MEMORY, THREAD, PLATFORM.
 */
static tkui_status session_create(tkui_sdl_window *window,
                                  tkui_sdl_edit *editor,
                                  tkui_sdl_edit_session **result)
{
    tkui_sdl_edit_session *session, *current;
    int visible, focused;
    tkui_status status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    status = session_status(tkui_sdl_window_input_state(window, &visible, &focused));
    if (status != TKUI_OK)
    {
        return status;
    }
    for (current = sessions; current; current = current->next)
    {
        if (editor && current->editor == editor)
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    session = (tkui_sdl_edit_session *)tkui_alloc(sizeof(*session));
    if (!session)
    {
        return TKUI_ERROR_MEMORY;
    }
    session->window = window;
    session->editor = editor;
    session->next = sessions;
    sessions = session;
    *result = session;
    return TKUI_OK;
}

/**
 * @brief Registers the editor handler with the previous argument requirements.
 * @param window Borrowed live window, not NULL.
 * @param editor Borrowed unique handler, not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM.
 */
tkui_status tkui_sdl_edit_session_create(tkui_sdl_window *window,
                                         tkui_sdl_edit *editor,
                                         tkui_sdl_edit_session **result)
{
    if (!editor)
    {
        if (result)
        {
            *result = NULL;
        }
        return TKUI_ERROR_ARGUMENT;
    }
    return session_create(window, editor, result);
}

/**
 * @brief Creates a text input owner for searching without a dummy editor model.
 * @param window Borrowed live window of UI thread, not NULL.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/MEMORY/THREAD/PLATFORM; input remains disabled.
 */
tkui_status tkui_sdl_edit_session_create_search(tkui_sdl_window *window,
                                                tkui_sdl_edit_session **result)
{
    return session_create(window, NULL, result);
}

/**
 * @brief Changes ownership of the input, dropping the local preedit after successful SDL stop.
 * @param session A modifiable session; not NULL.
 * @param enabled Non-zero value turns on, zero turns off input.
 * @return OK or error; re-enable of the active session does not restart the IME.
 */
tkui_status tkui_sdl_edit_session_focus(tkui_sdl_edit_session *session, int enabled)
{
    tkui_sdl_edit_session *current;
    tkui_status status = session_check(session);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!enabled)
    {
        tkui_sdl_event lost = { 0 };
        unsigned actions;
        if (session->active)
        {
            status = session_status(tkui_sdl_text_input(session->window, 0, NULL, 0));
            if (status != TKUI_OK)
            {
                return status;
            }
        }
        session->active = 0;
        lost.type = TKUI_SDL_EVENT_FOCUS_LOST;
        return session->editor ? tkui_sdl_edit_handle(session->editor, &lost, &actions) : TKUI_OK;
    }
    if (session->active)
    {
        return TKUI_OK;
    }
    for (current = sessions; current; current = current->next)
    {
        if (current != session && current->window == session->window && current->active)
        {
            status = tkui_sdl_edit_session_focus(current, 0);
            if (status != TKUI_OK)
            {
                return status;
            }
        }
    }
    status = session_status(tkui_sdl_text_input(session->window, 1, NULL, 0));
    if (status != TKUI_OK)
    {
        return status;
    }
    /* The ownership is marked immediately: even if the stop area fails, it can be safely repeated. */
    session->active = 1;
    if (session->has_area)
    {
        status = session_status(
            tkui_sdl_text_input_area_pixels(session->window, &session->area, session->cursor_x));
        if (status != TKUI_OK)
        {
            tkui_status stopped = tkui_sdl_edit_session_focus(session, 0);
            return stopped == TKUI_OK ? status : stopped;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Updates/remembers physical geometry without accessing another IME.
 * @param session A modifiable session; not NULL.
 * @param area The framebuffer area to be copied; not NULL, sizes are non-negative.
 * @param cursor_x Absolute physical X of the window cart.
 * @return OK or error saving the old cache.
 */
tkui_status tkui_sdl_edit_session_area(tkui_sdl_edit_session *session,
                                       const tkui_sdl_rect *area,
                                       int cursor_x)
{
    tkui_status status = session_check(session);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!area || area->width < 0 || area->height < 0)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (session->active)
    {
        status = session_status(tkui_sdl_text_input_area_pixels(session->window, area, cursor_x));
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    session->area = *area;
    session->cursor_x = cursor_x;
    session->has_area = 1;
    return TKUI_OK;
}

/**
 * @brief Checks window routing and agrees the local composition with the system IME.
 * @param session A modifiable session; not NULL.
 * @param event Borrowed snapshot; not NULL.
 * @param actions Required output bits TKUI_SDL_EDIT_*.
 * @return OK or error; foreign/inactive events are ignored.
 */
tkui_status tkui_sdl_edit_session_handle(tkui_sdl_edit_session *session,
                                         const tkui_sdl_event *event,
                                         unsigned *actions)
{
    const char *preedit;
    int start, length;
    unsigned handled = 0;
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
    status = session_check(session);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!session->active || event->window != session->window)
    {
        return TKUI_OK;
    }
    preedit = session->editor ? tkui_sdl_edit_preedit(session->editor, &start, &length) : "";
    if (event->type == TKUI_SDL_EVENT_FOCUS_LOST || event->type == TKUI_SDL_EVENT_HIDDEN ||
        event->type == TKUI_SDL_EVENT_CLOSE)
    {
        int had_preedit = *preedit != 0;
        status = tkui_sdl_edit_session_focus(session, 0);
        if (status == TKUI_OK && had_preedit)
        {
            *actions = TKUI_SDL_EDIT_PREEDIT;
        }
        return status;
    }
    if (!session->editor)
    {
        /* The search control chooses its own response to the confirmation and IME composition. */
        return TKUI_OK;
    }
    if (event->type == TKUI_SDL_EVENT_KEY_DOWN && event->key == TKUI_SDL_KEY_ESCAPE && *preedit)
    {
        status = session_status(tkui_sdl_text_input_clear(session->window));
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    status = tkui_sdl_edit_handle(session->editor, event, &handled);
    if (status == TKUI_OK)
    {
        *actions = handled;
    }
    return status;
}

/**
 * @brief Returns local ownership of the input without referring to SDL.
 * @param session Borrowed UI thread session or NULL.
 * @return 1 for active session, otherwise 0.
 */
int tkui_sdl_edit_session_active(const tkui_sdl_edit_session *session)
{
    return session && session->active;
}

/**
 * @brief Stops the session itself and removes it from the UI thread registry.
 * @param session The session to be transmitted is either NULL.
 * @return OK or error; failed completion saves the object for retry.
 */
tkui_status tkui_sdl_edit_session_destroy(tkui_sdl_edit_session *session)
{
    tkui_sdl_edit_session **link;
    tkui_status status;
    if (!session)
    {
        return TKUI_OK;
    }
    status = tkui_sdl_edit_session_focus(session, 0);
    if (status != TKUI_OK)
    {
        return status;
    }
    for (link = &sessions; *link; link = &(*link)->next)
    {
        if (*link == session)
        {
            *link = session->next;
            tkui_free(session);
            return TKUI_OK;
        }
    }
    return TKUI_ERROR_ARGUMENT;
}
