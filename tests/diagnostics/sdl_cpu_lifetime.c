/** @file @brief Minimal SDL-only reproducer of CPU window completion without Tactik/text/IME. */
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Presents a series of full and partial frames that exceeds the number of SHM buffers.
 * @param window Borrowing the live CPU window of the current thread; not NULL.
 * @return Zero for success; one for surface, drawing or representation error.
 */
static int probe_frames(SDL_Window *window)
{
    SDL_Surface *surface = SDL_GetWindowSurface(window);
    SDL_Rect dirty = { 7, 9, 13, 17 };
    int frame;
    if (!surface ||
        !SDL_FillSurfaceRect(surface, NULL, SDL_MapSurfaceRGB(surface, 180, 190, 200)) ||
        !SDL_UpdateWindowSurface(window))
    {
        return 1;
    }
#if defined(TACTIK_TEST_NATIVE_WAYLAND)
    /* Checking the default native choice, not a successful fallback after a GPU failure. */
    if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0 && SDL_GetRenderer(window))
    {
        SDL_SetError("Wayland CPU framebuffer unexpectedly uses a renderer");
        return 1;
    }
#endif
    /* The partial frame should preserve the rest of the image when changing the SHM buffer. */
    for (frame = 0; frame < 12; ++frame)
    {
        if (!SDL_FillSurfaceRect(
                surface, &dirty, SDL_MapSurfaceRGB(surface, (Uint8)(frame * 20), 30, 40)) ||
            !SDL_UpdateWindowSurfaceRects(window, &dirty, 1))
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Checks the acceptance of the new logical size and draws into the re-created surface.
 * @param window Borrowing the live CPU window of the current thread; not NULL.
 * @param width Positive width in SDL logical units.
 * @param height Positive height in SDL logical units.
 * @return Zero after resize and submission; one if failed or ignored size.
 */
static int probe_resize(SDL_Window *window, int width, int height)
{
    int actual_width;
    int actual_height;
    if (!SDL_SetWindowSize(window, width, height) || !SDL_SyncWindow(window) ||
        !SDL_GetWindowSize(window, &actual_width, &actual_height) || actual_width != width ||
        actual_height != height)
    {
        return 1;
    }
    return probe_frames(window);
}

/**
 * @brief Creates, represents and releases the CPU window using only SDL.
 * @return Zero on success, one on failure; checks resize and releases SDL after init.
 */
static int probe_window(void)
{
    SDL_Window *window;
    int result = 1;
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    window = SDL_CreateWindow("SDL-only CPU lifetime", 320, 200, 0);
    if (window)
    {
        /* With a hidden window, the compositor can hold all SHM buffers; drawing does not wait for release. */
        if (!probe_frames(window) && SDL_HideWindow(window) && !probe_frames(window) &&
            SDL_ShowWindow(window) && SDL_SyncWindow(window) && !probe_frames(window) &&
            !probe_resize(window, 321, 211) && !probe_resize(window, 96, 64))
        {
            SDL_Delay(100);
            result = 0;
        }
        SDL_DestroyWindow(window);
    }
    if (result)
    {
        fprintf(stderr, "SDL CPU window: %s\n", SDL_GetError());
    }
    SDL_Quit();
    return result;
}

/**
 * @brief Repeats the pure SDL lifecycle to distinguish one-time and incremental driver leakage.
 * @param argc The number of arguments; assume zero or one custom argument.
 * @param argv Borrowing OS strings; argv[1] specifies 1..100 cycles without spaces and suffix.
 * @return Zero for SDL success, one for failure, 2 for incorrect CLI; sanitizer can change code.
 */
int main(int argc, char **argv)
{
    long cycles = 1;
    long index;
    if (argc == 2)
    {
        char *end;
        cycles = strtol(argv[1], &end, 10);
        if (argv[1][0] < '0' || argv[1][0] > '9' || *end || cycles < 1 || cycles > 100)
        {
            return 2;
        }
    }
    else if (argc != 1)
    {
        return 2;
    }
    for (index = 0; index < cycles; ++index)
    {
        if (probe_window())
        {
            return 1;
        }
    }
    printf("SDL-only cycles completed: %ld\n", cycles);
    return 0;
}
