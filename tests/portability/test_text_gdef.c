/** @file test_text_gdef.c @brief Checks for real GDEF carets, GPOS offset and safe fallback. */
#include "../../src/platform/tkui_text.h"
#include <stdio.h>

/** @brief Known coordinates of the custom font at 100 px/em. */
typedef struct caret_case
{
    const char *text;
    size_t first, second;
    int first_x, second_x, advance;
} caret_case;

/**
 * @brief Checks GDEF and fallback without dependence on installed system fonts.
 * @return 0 if all coordinates match, 1 if there is a loading, shaping or geometry error.
 */
int main(void)
{
    const caret_case cases[] = { { "ffi", 1, 2, 25, 75, 90 },
                                 { "ffl", 1, 2, 33, 67, 100 },
                                 { "ff", 1, 0, 50, 0, 100 },
                                 { "fi", 1, 0, 50, 0, 100 },
                                 { "\xd9\x84\xd8\xa7", 2, 0, 25, 0, 100 } };
    tkui_text_font *font = NULL;
    size_t index;
    int failures = 0;
    if (tkui_text_font_open("caret-fixture.ttf", 100, &font) != TKUI_TEXT_OK)
    {
        fprintf(stderr, "Cannot open the generated caret fixture.\n");
        return 1;
    }
    for (index = 0; index < sizeof(cases) / sizeof(cases[0]); ++index)
    {
        tkui_text_layout *layout = NULL;
        tkui_text_metrics metrics = { 0 };
        tkui_text_caret caret = { cases[index].first, TKUI_TEXT_DOWNSTREAM };
        int first = -1, second = -1;
        tkui_text_rect rectangles[2];
        size_t required = 0;
        if (tkui_text_layout_create(font, cases[index].text, TKUI_TEXT_AUTO, &layout) !=
            TKUI_TEXT_OK)
        {
            ++failures;
            continue;
        }
        if (tkui_text_layout_metrics(layout, &metrics) != TKUI_TEXT_OK ||
            metrics.glyph_count != 1 || metrics.advance != cases[index].advance ||
            tkui_text_grapheme_geometry(layout, &caret, &first) != TKUI_TEXT_OK ||
            first != cases[index].first_x)
        {
            ++failures;
            fprintf(stderr,
                    "GDEF case %zu: first=%d, expected=%d; glyphs=%zu, advance=%d\n",
                    index,
                    first,
                    cases[index].first_x,
                    metrics.glyph_count,
                    metrics.advance);
        }
        if (cases[index].second)
        {
            caret.byte_offset = cases[index].second;
            if (tkui_text_grapheme_geometry(layout, &caret, &second) != TKUI_TEXT_OK ||
                second != cases[index].second_x ||
                tkui_text_selection_rects(
                    layout, cases[index].first, cases[index].second, rectangles, 2, &required) !=
                    TKUI_TEXT_OK ||
                required != 1 || rectangles[0].x != first || rectangles[0].width != second - first)
            {
                ++failures;
                fprintf(stderr,
                        "GDEF case %zu: second=%d, expected=%d\n",
                        index,
                        second,
                        cases[index].second_x);
            }
        }
        tkui_text_layout_destroy(layout);
    }
    tkui_text_font_destroy(font);
    return failures ? 1 : 0;
}
