/* The scene's command-line options are shared by both language examples. */
#ifndef TACTIK_EXAMPLES_SDL_APP_OPTIONS_H
#define TACTIK_EXAMPLES_SDL_APP_OPTIONS_H
#include <stdio.h>
#include <string.h>

/**
 * @brief Parses the parameters of the example without dependence on the window system.
 * @param argc Number of CRT arguments; not less than 1.
 * @param argv Borrowed array of CRT strings; non-NULL, ASCII parameters.
 * @return 0 for normal start, 1/2 for smoke light/dark, 3/4 for compact light/dark;
 * -1 if unknown. Compact mode checks the scroll of the present form.
 */
static int sdl_app_example_mode(int argc, char **argv)
{
    if (argc == 1)
    {
        return 0;
    }
    if (argc == 2 && !strcmp(argv[1], "--smoke"))
    {
        return 1;
    }
    if (argc == 2 && !strcmp(argv[1], "--smoke-dark"))
    {
        return 2;
    }
    if (argc == 2 && !strcmp(argv[1], "--smoke-compact"))
    {
        return 3;
    }
    if (argc == 2 && !strcmp(argv[1], "--smoke-dark-compact"))
    {
        return 4;
    }
    fprintf(
        stderr, "Usage: %s [--smoke|--smoke-dark|--smoke-compact|--smoke-dark-compact]\n", argv[0]);
    return -1;
}

#endif
