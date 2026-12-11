/** @file sdl_editor_c.c @brief Runs the UTF-8 SDL3 scene as a regular C99 program with a CRT. */
#include "../shared/sdl_editor_view.h"

/**
 * @brief Runs the example --smoke or --smoke-high-contrast with local HC policy.
 * @param argc Number of CRT arguments; not less than 1.
 * @param argv Borrowed CRT array; only ASCII auto-check parameters are recognized.
 * @return 0 on success, otherwise 1; UTF-8 font path is read from the environment.
 */
int main(int argc, char **argv)
{
    int smoke = 0;
    if (argc == 2 && strcmp(argv[1], "--smoke") == 0)
    {
        smoke = 1;
    }
    else if (argc == 2 && strcmp(argv[1], "--smoke-high-contrast") == 0)
    {
        smoke = 2;
    }
#ifndef TACTIK_EXAMPLE_SMOKE
    if (smoke)
    {
        fprintf(stderr, "Smoke mode requires BUILD_TESTING=ON\n");
        return 1;
    }
#endif
    return sdl_editor_demo_run(smoke);
}
