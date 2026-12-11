/** @file cpp_gallery_smoke.hpp @brief Checking the presented frame of the main C++ gallery. */
#ifndef TACTIK_CPP_GALLERY_SMOKE_HPP
#define TACTIK_CPP_GALLERY_SMOKE_HPP
#ifdef TACTIK_EXAMPLE_SMOKE
#include <SDL3/SDL.h>
#include <cstdint>
#include <cstring>

namespace gallery
{
/**
 * @brief Looks for the pixel of the directive color within the glyphs of the first token of the editor shown.
 * @param state Live tab of the current window after the first presentation.
 * @param surface The borrowed window surface in physical pixels or nullptr.
 * @param theme The active palette of the current frame application.
 * @param high_contrast true when displaying in high contrast system colors.
 * @return true when the glyph is displayed in the directive color, false when expected or error.
 */
inline bool code_smoke_pixels(const code_page &state,
                              SDL_Surface *surface,
                              const tactik::theme &theme,
                              bool high_contrast) noexcept
{
    tactik::pixel_rect first{}, last{};
    tactik::code_theme palette{};
    if (!surface || !state.editor.anchor(0, first) || !state.editor.anchor(8, last) ||
        tactik::make_code_theme(palette, theme, high_contrast) != TKUI_OK)
    {
        return false;
    }
    const auto color = palette.tokens[TKUI_CODE_TOKEN_DIRECTIVE].color;
    for (int y = first.y; y < first.y + first.height && y < surface->h; ++y)
    {
        for (int x = first.x + 1; x < last.x && x < surface->w; ++x)
        {
            Uint8 r, g, b, alpha;
            if (SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &alpha) &&
                std::abs(int(r) - int((color >> 16) & 255)) <= 12 &&
                std::abs(int(g) - int((color >> 8) & 255)) <= 12 &&
                std::abs(int(b) - int(color & 255)) <= 12)
            {
                return true;
            }
        }
    }
    return false;
}

/** @brief Performs a check on the UI thread before destroying the main window. */
struct smoke_run
{
    const char *mode = SDL_getenv("TACTIK_DEMO_SMOKE");
    SDL_WindowID native = 0;
    Uint64 deadline = 0;
    bool checked = false;

    /**
     * @brief Determines whether one of the auto-shutdown modes is requested.
     * @return true for non-empty TACTIK_DEMO_SMOKE.
     */
    bool requested() const noexcept
    {
        return mode && *mode;
    }

    /**
     * @brief Determines whether the frame should contain the presented editor token.
     * @return true for both tested lighting schemes.
     */
    bool code_requested() const noexcept
    {
        return requested() &&
               (std::strcmp(mode, "code") == 0 || std::strcmp(mode, "code_custom") == 0);
    }

    /**
     * @brief Passes the shutdown request to the regular SDL queue.
     * @param id The valid SDL main window identifier.
     * @return true after queuing the event.
     */
    static bool post_close(SDL_WindowID id) noexcept
    {
        SDL_Event request{};
        request.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
        request.window.windowID = id;
        return SDL_PushEvent(&request);
    }

    /**
     * @brief Repeats the check after allowing time to the background reader.
     * @param context The window identifier passed through uintptr_t without a state pointer.
     * @param timer The identifier of the SDL one-time timer.
     * @param interval The expiration time in milliseconds.
     * @return Zero stops the timer, the next check is assigned by the UI thread.
     */
    static Uint32 SDLCALL retry(void *context, SDL_TimerID timer, Uint32 interval) noexcept
    {
        (void)timer;
        (void)interval;
        post_close(static_cast<SDL_WindowID>(reinterpret_cast<std::uintptr_t>(context)));
        return 0;
    }

    /**
     * @brief Triggers automatic queued closure after the window is displayed.
     * @param window The active main window of the SDL backend, borrowed.
     * @return true when the window ID is received and the event is successfully set.
     */
    bool start(const tactik::window &window) noexcept
    {
        native = SDL_GetWindowID(static_cast<SDL_Window *>(window.native_handle()));
        return native && post_close(native);
    }

    /**
     * @brief Checks for surface color difference and saves BMP on request.
     * @param surface Borrowed window surface, nullptr means error.
     * @return true if the image is available and saved successfully, if a snapshot is requested.
     */
    static bool inspect(SDL_Surface *surface) noexcept
    {
        Uint8 base_r, base_g, base_b, alpha;
        if (!surface || !SDL_ReadSurfacePixel(surface, 0, 0, &base_r, &base_g, &base_b, &alpha))
        {
            return false;
        }
        for (int y = 0; y < surface->h; ++y)
        {
            for (int x = 0; x < surface->w; ++x)
            {
                Uint8 r, g, b;
                if (SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &alpha) &&
                    (r != base_r || g != base_g || b != base_b))
                {
                    const char *path = SDL_getenv("TACTIK_SDL_SMOKE_CAPTURE");
                    return !path || !*path || SDL_SaveBMP(surface, path);
                }
            }
        }
        return false;
    }

    /**
     * @brief Checks the window immediately before accepting its closure.
     * @param ui Borrowed state of running application.
     * @param code Borrowed editor with its current schema.
     * @param event A close event that allows cancellation before the highlight is prepared.
     * @return Returns nothing. If it does not match, it saves an error for CTest.
     */
    void closing(workspace &ui, const code_page &code, tactik::event &event) noexcept
    {
        if (!native)
        {
            return;
        }
        auto *window = SDL_GetWindowFromID(native);
        auto *surface = window ? SDL_GetWindowSurface(window) : nullptr;
        bool high_contrast = false;
        const auto theme = ui.app.effective_theme(high_contrast);
        if (code_requested() && !code_smoke_pixels(code, surface, theme, high_contrast))
        {
            const auto now = SDL_GetTicks();
            if (!deadline)
            {
                deadline = now + 5000;
            }
            if (now < deadline &&
                SDL_AddTimer(
                    30, retry, reinterpret_cast<void *>(static_cast<std::uintptr_t>(native))))
            {
                event.cancel();
                return;
            }
            ui.check(TKUI_ERROR_FORMAT);
        }
        checked = true;
        if (!inspect(surface))
        {
            ui.check(TKUI_ERROR_FORMAT);
        }
    }
};
}
#endif
#endif
