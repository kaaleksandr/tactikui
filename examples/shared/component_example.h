/** @file @brief Common entry points for the standalone C99 widget examples. */
#ifndef TACTIK_COMPONENT_EXAMPLE_H
#define TACTIK_COMPONENT_EXAMPLE_H

#include "tactik/tkui_utf8.h"

/**
 * @brief Run a component example, optionally closing its window after construction.
 * @param title Non-null UTF-8 window title, borrowed for the call.
 * @param build Non-null scene builder called once after window creation.
 * @param argc Number of command-line arguments, including the executable.
 * @param argv Borrowed argument array. Pass --smoke for the construction test.
 * @return Event loop result, or 1 if setup or the smoke close fails.
 */
int example_run(const char *title, int (*build)(tkui_window *), int argc, char **argv);

/**
 * @brief Set a child's layout dimensions while retaining its other layout settings.
 * @param widget Borrowed widget, or NULL if construction failed.
 * @param width Width in DIP, TKUI_AUTO or TKUI_FILL.
 * @param height Height in DIP, TKUI_AUTO or TKUI_FILL.
 * @return Nonzero on success, zero for an invalid widget or layout.
 */
int example_size(tkui_widget *widget, int width, int height);

#endif
