/** @file test_sdl_app_layout_text.c @brief The height of the actual Unicode wrap after width allocation. */
#include "../../src/platform/tkui_sdl_app_internal.h"
#include "../../src/platform/tkui_sdl_app_text_internal.h"
#include "../../src/platform/tkui_text_block.h"
#include <stdio.h>

/** @brief The number of violations also checked in Release. */
static int failures;

/** @brief Borrowing font/text and observed internal width of height-pass. */
typedef struct leaf_text
{
    tkui_text_font *font;
    const char *text;
    int width;
    int fail;
} leaf_text;

/**
 * @brief Considers a violation with the line number.
 * @param valid Nonzero on success.
 * @param line Source line number.
 * @return Returns nothing; increases failures on failure.
 */
static void check(int valid, int line)
{
    if (!valid)
    {
        ++failures;
        fprintf(stderr, "layout text: %d\n", line);
    }
}

/** @brief Checks the expression exactly once independent of NDEBUG. */
#define CHECK(expression) check((expression) != 0, __LINE__)

/**
 * @brief Measures the actual text block; width is not limited, height uses wrap.
 * @param widget Unused borrowed sheet without children.
 * @param available_width The internal width of the height-pass or -1 for width.
 * @param vertical Zero for width, one for height.
 * @param extent Required output size without padding.
 * @param context Borrowed leaf_text; not NULL, font/text are valid until returned.
 * @return OK or preparation error; fail=1 injects one MEMORY before building the block.
 */
static tkui_status measure_text(
    const tkui_widget *widget, int available_width, int vertical, int *extent, void *context)
{
    leaf_text *leaf = (leaf_text *)context;
    tkui_text_block *block = NULL;
    tkui_text_block_metrics metrics;
    tkui_text_status status;
    (void)widget;
    if (leaf->fail)
    {
        leaf->fail = 0;
        return TKUI_ERROR_MEMORY;
    }
    if (vertical)
    {
        leaf->width = available_width;
        status = tkui_text_block_create_unicode_wrapped(
            leaf->font, leaf->text, TKUI_TEXT_AUTO, 0, available_width, &block);
    }
    else
    {
        status = tkui_text_block_create(leaf->font, leaf->text, TKUI_TEXT_AUTO, 0, &block);
    }
    if (status != TKUI_TEXT_OK)
    {
        return TKUI_ERROR_FORMAT;
    }
    status = tkui_text_block_measure(block, &metrics);
    if (status == TKUI_TEXT_OK)
    {
        *extent = vertical ? metrics.height : metrics.width;
    }
    tkui_text_block_destroy(block);
    return status == TKUI_TEXT_OK ? TKUI_OK : TKUI_ERROR_FORMAT;
}

/**
 * @brief Compares the height of the sheet with the independent block to the expected internal width.
 * @param leaf Borrowing context font/text; not NULL.
 * @param node Borrowed placed sheet; not NULL, padding=2 px.
 * @param width The expected internal width in physical pixels.
 * @return Returns nothing; the temporary block is released.
 */
static void check_height(const leaf_text *leaf, const tkui_widget *node, int width)
{
    tkui_text_block *block = NULL;
    tkui_text_block_metrics metrics;
    CHECK(leaf->width == width);
    CHECK(tkui_text_block_create_unicode_wrapped(
              leaf->font, leaf->text, TKUI_TEXT_AUTO, 0, width, &block) == TKUI_TEXT_OK);
    if (block)
    {
        CHECK(tkui_text_block_measure(block, &metrics) == TKUI_TEXT_OK);
        CHECK(node->state.layout_bounds.bottom - node->state.layout_bounds.top ==
              metrics.height + 4);
    }
    tkui_text_block_destroy(block);
}

/**
 * @brief Tests Row and Grid inside Column with two real portable text sheets.
 * @return 0 on success, otherwise 1; does not create OS window, font is released before return.
 */
int main(void)
{
    tkui_widget window = { 0 }, root = { 0 }, row = { 0 }, fixed = { 0 };
    tkui_widget first = { 0 }, second = { 0 };
    tkui_theme theme;
    tkui_text_font *font = NULL;
    leaf_text first_text = { 0 }, second_text = { 0 };
    int previous_height;
    tkui_theme_light(&theme);
    CHECK(tkui_sdl_app_font_open(NULL, &theme, NULL, 1, 0, "collection-fixture.ttc", 1, &font) ==
          TKUI_OK);
    if (!font)
    {
        return 1;
    }
    tkui_widget_state_init(&window.state, NULL, NULL, TKUI_WINDOW, 1);
    tkui_widget_state_init(&root.state, NULL, &window, TKUI_COLUMN_LAYOUT, 2);
    tkui_widget_state_init(&row.state, NULL, &root, TKUI_ROW_LAYOUT, 3);
    tkui_widget_state_init(&fixed.state, NULL, &row, TKUI_SPACER, 4);
    tkui_widget_state_init(&first.state, NULL, &row, TKUI_LABEL, 5);
    tkui_widget_state_init(&second.state, NULL, &root, TKUI_LABEL, 6);
    window.state.first_child = &root;
    root.state.first_child = &row;
    row.state.next = &second;
    row.state.first_child = &fixed;
    fixed.state.next = &first;
    root.state.layout.padding = 4;
    root.state.layout.gap = 3;
    row.state.layout.gap = 2;
    fixed.state.layout.width = 20;
    fixed.state.layout.height = 12;
    first.state.layout.width = TKUI_FILL;
    first.state.layout.padding = 2;
    second.state.layout.padding = 2;
    first.measure = measure_text;
    first.measure_context = &first_text;
    second.measure = measure_text;
    second.measure_context = &second_text;
    first_text.font = font;
    first_text.text = "AAAA AAAA AAAA AAAA AAAA AAAA";
    second_text = first_text;
    window.size.pixel_width = 160;
    window.size.pixel_height = 1000;
    window.size.display_scale = 1;
    CHECK(tkui_sdl_app_layout(&window) == TKUI_OK);
    check_height(&first_text, &first, 126);
    check_height(&second_text, &second, 148);
    previous_height = row.state.desired_h;
    window.size.pixel_width = 90;
    CHECK(tkui_sdl_app_layout(&window) == TKUI_OK);
    check_height(&first_text, &first, 56);
    check_height(&second_text, &second, 78);
    CHECK(row.state.desired_h > previous_height);
    CHECK(second.state.layout_bounds.top == row.state.layout_bounds.bottom + 3);
    first_text.fail = 1;
    CHECK(tkui_sdl_app_layout(&window) == TKUI_ERROR_MEMORY);
    CHECK(tkui_sdl_app_layout(&window) == TKUI_OK);
    check_height(&first_text, &first, 56);
    /* The same row in the grid should wrap the final width of the FILL cell. */
    row.state.kind = TKUI_GRID_LAYOUT;
    row.grid = tkui_sdl_app_grid_allocate(1, 2, 0);
    CHECK(row.grid);
    if (row.grid)
    {
        row.grid->column_tracks[0].track.size = 20;
        row.grid->column_tracks[1].track.size = TKUI_FILL;
        window.size.pixel_width = 160;
        CHECK(tkui_sdl_app_layout(&window) == TKUI_OK);
        check_height(&first_text, &first, 126);
        check_height(&second_text, &second, 148);
        previous_height = row.state.desired_h;
        window.size.pixel_width = 90;
        CHECK(tkui_sdl_app_layout(&window) == TKUI_OK);
        check_height(&first_text, &first, 56);
        check_height(&second_text, &second, 78);
        CHECK(row.state.desired_h > previous_height);
        CHECK(second.state.layout_bounds.top == row.state.layout_bounds.bottom + 3);
        tkui_free(row.grid);
    }
    tkui_text_font_destroy(font);
    return failures ? 1 : 0;
}
