/** @file sdl_smoke_surface.h @brief General CPU-surface testing of SDL examples. */
#ifndef TACTIK_EXAMPLES_SDL_SMOKE_SURFACE_H
#define TACTIK_EXAMPLES_SDL_SMOKE_SURFACE_H
#include <SDL3/SDL.h>
#include <string.h>

/**
 * @brief Checks the heterogeneity of the actual SDL surface and optional snapshot recording.
 * @param surface Borrowing live window surface or NULL for a diagnosed failure.
 * @param capture Optional UTF-8 path of BMP; NULL/empty string does not create file.
 * @return 1 if the RGB image is not homogeneous and the optional BMP image is successful, otherwise 0.
 */
static int sdl_app_smoke_surface(SDL_Surface *surface, const char *capture)
{
    int different = 0;
    int saved = 1;
    SDL_Surface *converted = NULL;
    if (surface)
    {
        converted = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_ARGB8888);
    }
    if (converted && SDL_LockSurface(converted))
    {
        Uint32 background;
        int x, y;
        memcpy(&background, converted->pixels, sizeof(background));
        for (y = 0; y < converted->h && !different; ++y)
        {
            const Uint8 *row = (const Uint8 *)converted->pixels + (size_t)y * converted->pitch;
            for (x = 0; x < converted->w; ++x)
            {
                Uint32 pixel;
                memcpy(&pixel, row + (size_t)x * sizeof(pixel), sizeof(pixel));
                if ((pixel & 0xffffffu) != (background & 0xffffffu))
                {
                    different = 1;
                    break;
                }
            }
        }
        SDL_UnlockSurface(converted);
    }
    if (converted && capture && *capture)
    {
        saved = SDL_SaveBMP(converted, capture);
    }
    SDL_DestroySurface(converted);
    return different && saved;
}

#endif
