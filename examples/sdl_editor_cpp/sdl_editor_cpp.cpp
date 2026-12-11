/** @file sdl_editor_cpp.cpp @brief The same UTF-8 SDL3 scene compiled by strict C++14 with CRT. */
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
#ifndef TACTIK_EXAMPLE_SMOKE
    if (smoke)
    {
        fprintf(stderr, "Smoke mode requires BUILD_TESTING=ON\n");
        return 1;
    }
#endif
    return sdl_editor_demo_run(smoke);
}
