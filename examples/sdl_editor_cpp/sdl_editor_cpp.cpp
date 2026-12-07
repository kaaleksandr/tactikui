/** @file sdl_editor_cpp.cpp @brief The same UTF-8 SDL3 scene compiled by strict C++14 with CRT. */
#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstring>
#include "../shared/sdl_editor_view.h"

/**
 * @brief Runs the example, --smoke or --smoke-high-contrast from C++14.
 * @param argc Number of CRT arguments; not less than 1.
 * @param argv Borrowing CRT arguments; using ASCII auto-check parameters.
 * @return 0 on success, otherwise 1; no new C++ dependencies are required.
 */
int main(int argc, char **argv)
{
    int smoke = 0;
    if (argc == 2 && std::strcmp(argv[1], "--smoke") == 0)
    {
        smoke = 1;
    }
    else if (argc == 2 && std::strcmp(argv[1], "--smoke-high-contrast") == 0)
    {
        smoke = 2;
    }
    SDL_SetMainReady();
    return sdl_editor_demo_run(smoke);
}
