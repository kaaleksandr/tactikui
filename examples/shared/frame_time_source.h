/** @file frame_time_source.h @brief Example text for C99 and C++14 gallery editors. */
#ifndef TACTIK_FRAME_TIME_SOURCE_H
#define TACTIK_FRAME_TIME_SOURCE_H

/** @brief Demonstration document, the coordinates of the annotations are calculated by its UTF-8 bytes. */
static const char demo_frame_source[] =
    "#include <cstddef>\n"
    "\n"
    "/**\n"
    " * @brief Calculates the average duration of the frame.\n"
    " * @param frames Duration in milliseconds; NULL allow for count = 0.\n"
    " * @param count Number of measurements.\n"
    " * @return Average in milliseconds or 0 for an empty set.\n"
    " */\n"
    "double mean_frame_ms(const double *frames, std::size_t count)\n"
    "{\n"
    "    if (count == 0)\n"
    "    {\n"
    "        return 0.0;\n"
    "    }\n"
    "\n"
    "    auto total = 0.0;\n"
    "    for (std::size_t i = 0; i < count; ++i)\n"
    "    {\n"
    "        total += frames[i];\n"
    "    }\n"
    "    return total / count;\n"
    "}\n";

#endif
