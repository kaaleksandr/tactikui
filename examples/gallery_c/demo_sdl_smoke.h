/** @file demo_sdl_smoke.h @brief Checking the frame of a large SDL scene before actual closure. */
#ifndef TACTIK_DEMO_SDL_SMOKE_H
#define TACTIK_DEMO_SDL_SMOKE_H
#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
#define SDL_MAIN_HANDLED
#include "../shared/sdl_smoke_surface.h"

/** @brief The state of one smoke UI thread borrowing the main window before exiting run. */
static struct
{
    tkui_window *window;
    SDL_WindowID native;
    int checked;
    Uint64 code_deadline;
} demo_sdl_smoke;

/**
 * @brief Puts the closure in the SDL queue so that the first prepare can present the frame.
 * @param window Borrowed main window until the end of run; not NULL.
 * @return OK or PLATFORM; the only remaining SDK window after companion check is expected.
 */
static tkui_status demo_sdl_smoke_start(tkui_window *window)
{
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_Event event = { 0 };
    if (!windows || count != 1)
    {
        SDL_free(windows);
        return TKUI_ERROR_PLATFORM;
    }
    demo_sdl_smoke.window = window;
    demo_sdl_smoke.native = SDL_GetWindowID(windows[0]);
    demo_sdl_smoke.checked = 0;
    demo_sdl_smoke.code_deadline = 0;
    SDL_free(windows);
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = demo_sdl_smoke.native;
    return SDL_PushEvent(&event) ? TKUI_OK : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Returns the check in the UI thread after preparing the next frame.
 * @param userdata The window identifier packaged in uintptr_t, no memory is used.
 * @param timerID The identifier of the SDL one-time timer.
 * @param interval The elapsed interval in milliseconds.
 * @return 0, re-waiting assigns only UI threads.
 */
static Uint32 SDLCALL demo_code_smoke_retry(void *userdata, SDL_TimerID timerID, Uint32 interval)
{
    SDL_Event event = { 0 };
    (void)timerID;
    (void)interval;
    event.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = (SDL_WindowID)(uintptr_t)userdata;
    SDL_PushEvent(&event);
    return 0;
}

/**
 * @brief Checks the color of the glyphs of the first token on the actual editor surface.
 * @param view Borrowing scene with an open document.
 * @param surface The window surface represented is SDL or NULL on failure.
 * @return 1 when a glyph is detected in the directive color; 0 before the final version is submitted.
 */
static int demo_code_smoke_pixels(demo_view *view, SDL_Surface *surface)
{
    tkui_pixel_rect first, last;
    tkui_code_theme palette;
    tkui_theme theme = tkui_app_theme(view->app);
    tkui_color expected;
    int x, y;
    if (!surface || !tkui_code_editor_anchor(view->code_editor, 0, &first) ||
        !tkui_code_editor_anchor(view->code_editor, 8, &last) ||
        tkui_code_theme_init(&palette, &theme, demo_high_contrast()) != TKUI_OK)
    {
        return 0;
    }
    expected = palette.tokens[TKUI_CODE_TOKEN_DIRECTIVE].color;
    for (y = first.y; y < first.y + first.height && y < surface->h; ++y)
    {
        for (x = first.x + 1; x < last.x && x < surface->w; ++x)
        {
            Uint8 r, g, b, alpha;
            if (SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &alpha) &&
                abs((int)r - (int)((expected >> 16) & 255)) <= 12 &&
                abs((int)g - (int)((expected >> 8) & 255)) <= 12 &&
                abs((int)b - (int)(expected & 255)) <= 12)
            {
                return 1;
            }
        }
    }
    return 0;
}

/**
 * @brief Checks the presented frame before destroying the window in the normal CLOSE handler.
 * @param view The borrowed state of the main stage; not NULL.
 * @param event Borrowed event; closure can be delayed until the backlight is ready.
 * @return Returns nothing; the violation is stored in operation_status.
 */
static void demo_sdl_smoke_event(demo_view *view, tkui_event_utf8 *event)
{
    if (event->type == TKUI_CLOSE && event->source == (tkui_widget *)demo_sdl_smoke.window)
    {
        SDL_Window *window = SDL_GetWindowFromID(demo_sdl_smoke.native);
        SDL_Surface *surface = window ? SDL_GetWindowSurface(window) : NULL;
        const char *capture =
            SDL_GetEnvironmentVariable(SDL_GetEnvironment(), "TACTIK_SDL_SMOKE_CAPTURE");
        if (tkui_tab_view_get_current_index(view->pages_parent) == DEMO_CODE_PAGE &&
            !demo_code_smoke_pixels(view, surface))
        {
            /* The first presentation may outstrip the background speaker. */
            Uint64 now = SDL_GetTicks();
            if (!demo_sdl_smoke.code_deadline)
            {
                demo_sdl_smoke.code_deadline = now + 5000;
            }
            if (now < demo_sdl_smoke.code_deadline &&
                SDL_AddTimer(30, demo_code_smoke_retry, (void *)(uintptr_t)demo_sdl_smoke.native))
            {
                event->cancel = 1;
                return;
            }
            demo_remember_status(view, TKUI_ERROR_FORMAT);
        }
        demo_sdl_smoke.checked = 1;
        if (!sdl_app_smoke_surface(surface, capture))
        {
            demo_remember_status(view, TKUI_ERROR_FORMAT);
        }
    }
}

/**
 * @brief Checks that run has actually delivered the closure after the frame is prepared.
 * @param view Borrowed scene state after run; not NULL.
 * @return Returns nothing; missed event returns PLATFORM, references are removed.
 */
static void demo_sdl_smoke_finish(demo_view *view)
{
    if (demo_sdl_smoke.window && !demo_sdl_smoke.checked)
    {
        demo_remember_status(view, TKUI_ERROR_PLATFORM);
    }
    demo_sdl_smoke.window = NULL;
    demo_sdl_smoke.native = 0;
}
#endif
#endif
