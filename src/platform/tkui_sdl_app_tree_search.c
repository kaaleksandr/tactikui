/** @file tkui_sdl_app_tree_search.c @brief SDL session and confirmed Unicode TreeView search. */
#include "tkui_sdl_app_internal.h"
#ifdef TACTIK_SDL_APP_TEXT
#include "tkui_sdl_app_tree_internal.h"
#include <tactik/core/tkui_tree_search.h>
#include <tactik/tkui_unicode.h>
#include "../core/tkui_unicode_internal.h"
#include <string.h>

/**
 * @brief Passes the search entry to the tree only when the focus of the active window is available.
 * @param node Live TreeView UI thread under SDK guard, not NULL.
 * @param window Live window scale and router, not NULL.
 * @return OK or session/area/cancel error; hidden inline session is silently cancelled.
 */
tkui_status tkui_sdl_app_tree_text_update(tkui_widget *node, tkui_window *window)
{
    if (node->state.tree_view.edit_active && !node->state.tree_view.edit_busy &&
        (!node->tree->edit_control->state.layout_placed ||
         !tkui_core_tree_enabled(&tkui_sdl_app_tree, node) ||
         !tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL)))
    {
        return tkui_sdl_app_tree_edit_finish(node->tree->edit_control, 2);
    }
    int focused = node->state.layout_placed && !node->state.dead && window->input.keyboard_active &&
                  window->input.focused == node->state.id &&
                  tkui_core_tree_enabled(&tkui_sdl_app_tree, node) &&
                  tkui_core_tree_visible(&tkui_sdl_app_tree, node, NULL, NULL);
    if (focused)
    {
        const tkui_core_rect *bounds = &node->state.layout_bounds;
        tkui_sdl_rect area = {
            bounds->left, bounds->top, bounds->right - bounds->left, bounds->bottom - bounds->top
        };
        tkui_status status =
            tkui_sdl_edit_session_area(node->tree->search_session, &area, bounds->left);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    else
    {
        tkui_core_prefix_search_reset(&node->state.tree_view.search);
        node->tree->composing = 0;
    }
    return tkui_sdl_edit_session_focus(node->tree->search_session, focused);
}

/**
 * @brief Looks for confirmed scalars on the current visible projection and publishes current atomically.
 * @param node Live TreeView under lifetime guard outside SDK guard, not NULL.
 * @param text Borrowing strict UTF-8 or NULL for empty input.
 * @return OK or FORMAT/prepare error; error saves prefix, composition, current and snapshot.
 */
static tkui_status tree_search(tkui_widget *node, const char *text)
{
    tkui_prefix_search previous = node->state.tree_view.search, candidate = previous;
    int current = node->state.tree_view.current, found_any = 0, composing = node->tree->composing;
    uint64_t now = tkui_sdl_ticks();
    size_t remaining;
    tkui_status status = TKUI_OK;
    if (!text || !*text)
    {
        node->tree->composing = 0;
        return TKUI_OK;
    }
    if (!tkui_utf8_validate(text))
    {
        return TKUI_ERROR_FORMAT;
    }
    remaining = strlen(text);
    while (remaining)
    {
        uint32_t scalar;
        size_t bytes = tkui_utf8_decode_scalar((const unsigned char *)text, remaining, &scalar);
        int found;
        status = tkui_core_tree_search_character(
            &candidate, &node->tree->model, &node->tree->projection, current, scalar, now, &found);
        if (status != TKUI_OK)
        {
            return status;
        }
        if (found >= 0)
        {
            current = found;
            found_any = 1;
        }
        text += bytes;
        remaining -= bytes;
    }
    /* CHANGE can continue searching by repeating TEXT; the new prefix should already be visible. */
    node->state.tree_view.search = candidate;
    node->tree->composing = 0;
    if (found_any)
    {
        status = tkui_sdl_app_tree_search_current(node, current);
        if (status != TKUI_OK)
        {
            node->state.tree_view.search = previous;
            node->tree->composing = composing;
        }
    }
    return status;
}

/**
 * @brief Separates preedit from TEXT and shields the SDK when changing owner/cleaning the composition.
 * @param node Live TreeView under router lifetime/SDK guard, not NULL.
 * @param notice Notification to the router.
 * @param event Borrowed snapshot or NULL outside EVENT.
 * @param window Live window router, not NULL; gets input_status.
 * @return 1 for input consumed, otherwise 0; CHANGE can delete the tree.
 */
int tkui_sdl_app_tree_text_notify(tkui_widget *node,
                                  tkui_sdl_input_notice notice,
                                  const tkui_sdl_event *event,
                                  tkui_window *window)
{
    if (notice == TKUI_SDL_INPUT_FOCUS_GAINED || notice == TKUI_SDL_INPUT_FOCUS_LOST)
    {
        tkui_core_prefix_search_reset(&node->state.tree_view.search);
        node->tree->composing = 0;
        window->input_status = notice == TKUI_SDL_INPUT_FOCUS_GAINED
                                   ? tkui_sdl_app_tree_text_update(node, window)
                                   : tkui_sdl_edit_session_focus(node->tree->search_session, 0);
    }
    if (notice != TKUI_SDL_INPUT_EVENT || !event)
    {
        return 0;
    }
    if (event->type == TKUI_SDL_EVENT_POINTER_DOWN)
    {
        tkui_core_prefix_search_reset(&node->state.tree_view.search);
    }
    if (event->type == TKUI_SDL_EVENT_TEXT || event->type == TKUI_SDL_EVENT_COMPOSITION)
    {
        if (!tkui_sdl_edit_session_active(node->tree->search_session))
        {
            return 1;
        }
        if (event->type == TKUI_SDL_EVENT_TEXT)
        {
            tkui_app *app = node->state.app;
            tkui_sdl_app_sdk_guard previous = tkui_sdl_app_sdk_enter(app), released = { 0, 0 };
            tkui_sdl_app_sdk_leave(app, released);
            window->input_status = tree_search(node, event->text);
            tkui_sdl_app_sdk_leave(app, previous);
        }
        else if (event->text && !tkui_utf8_validate(event->text))
        {
            window->input_status = TKUI_ERROR_FORMAT;
        }
        else
        {
            node->tree->composing = event->text && *event->text;
        }
        return 1;
    }
    if (event->type == TKUI_SDL_EVENT_KEY_DOWN && node->tree->composing)
    {
        if (event->key == TKUI_SDL_KEY_ESCAPE)
        {
            tkui_sdl_status status = tkui_sdl_text_input_clear(window->native);
            window->input_status = status == TKUI_SDL_OK ? TKUI_OK : TKUI_ERROR_PLATFORM;
            if (status == TKUI_SDL_OK)
            {
                node->tree->composing = 0;
            }
        }
        return 1;
    }
    return 0;
}
#endif
