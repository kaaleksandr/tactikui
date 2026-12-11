/** @file sdl_editor_smoke.h @brief Inject native text input into the editor examples. */
#ifndef TACTIK_EDITOR_SMOKE_H
#define TACTIK_EDITOR_SMOKE_H
#include <SDL3/SDL.h>

/**
 * @brief Places the user sequence in the current SDL queue for the CI.
 * @param demo Borrowed prepared scene; not NULL.
 * @return 1 for success; 0 for queue/window/focus failure.
 */
static int sdl_demo_smoke(sdl_editor_demo *demo)
{
    SDL_Window **windows;
    SDL_WindowID id = 0;
    SDL_Event event;
    tkui_sdl_event semantic;
    int count;
    memset(&semantic, 0, sizeof(semantic));
    while (tkui_sdl_wait(&semantic, 0) == TKUI_SDL_OK)
    {
        tkui_sdl_event_clear(&semantic);
    }
    windows = SDL_GetWindows(&count);
    if (windows && count == 1)
    {
        id = SDL_GetWindowID(windows[0]);
    }
    SDL_free(windows);
    if (!id)
    {
        return 0;
    }
    semantic.window = demo->window;
    semantic.type = TKUI_SDL_EVENT_SHOWN;
    if (tkui_sdl_input_handle(&demo->input, &semantic) != TKUI_SDL_OK)
    {
        return 0;
    }
    semantic.type = TKUI_SDL_EVENT_FOCUS_GAINED;
    if (tkui_sdl_input_handle(&demo->input, &semantic) != TKUI_SDL_OK ||
        tkui_sdl_input_focus(&demo->input, 2) != TKUI_SDL_OK)
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = id;
    event.text.text = "\xd0\x96"
                      "e\xcc\x81\xf0\x9f\x9a\x80";
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = SDLK_TAB;
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = id;
    event.text.text = "secret";
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = SDLK_RETURN;
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.windowID = id;
    event.key.key = SDLK_TAB;
    if (!SDL_PushEvent(&event))
    {
        return 0;
    }
    {
        const SDL_Keycode commands[] = { SDLK_HOME, SDLK_RIGHT, SDLK_HOME, SDLK_END, SDLK_C };
        size_t index;
        for (index = 0; index < sizeof(commands) / sizeof(commands[0]); ++index)
        {
            memset(&event, 0, sizeof(event));
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.windowID = id;
            event.key.key = commands[index];
            event.key.mod = SDL_KMOD_CTRL;
            if (index == 3)
            {
                event.key.mod |= SDL_KMOD_SHIFT;
            }
            if (!SDL_PushEvent(&event))
            {
                return 0;
            }
        }
    }
    memset(&event, 0, sizeof(event));
    event.type = SDL_EVENT_QUIT;
    return SDL_PushEvent(&event) ? 1 : 0;
}
#endif
