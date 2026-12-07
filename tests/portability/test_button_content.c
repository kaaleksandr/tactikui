/** @file test_button_content.c @brief Picture/caption geometry, compact string and int32_t border. */
#include <tactik/core/tkui_button_content.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs geometry error independently of NDEBUG.
 * @param condition Nonzero on success.
 * @param expression The borrowed string of the expression; not NULL.
 * @param line Source line number of the check.
 * @return Returns nothing; error increases failures.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Checks the expression once against the source line number. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Compares semi-open coordinates with independently specified geometry of the example.
 * @param rect Borrowing placement result; not NULL.
 * @param left The expected left edge in physical pixels.
 * @param top The expected top edge in physical pixels.
 * @param right Expected right half-open edge.
 * @param bottom Expected lower half-open edge.
 * @return Returns nothing; does not change the result of the placement.
 */
static void check_rect(const tkui_core_rect *rect, int left, int top, int right, int bottom)
{
    CHECK(rect->left == left && rect->top == top && rect->right == right && rect->bottom == bottom);
}

/**
 * @brief Checks given rectangles for four directions and three alignments.
 * @return Returns nothing; natural group is either 76×20 or 40×36 px.
 */
static void test_positions(void)
{
    tkui_button_content_input input = { 0 };
    tkui_button_content_placement result;
    input.bounds.left = 10;
    input.bounds.top = 20;
    input.bounds.right = 210;
    input.bounds.bottom = 100;
    input.padding = 8;
    input.text_width = 40;
    input.text_height = 20;
    input.image_width = 30;
    input.image_height = 10;
    input.gap = 6;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.clip, 18, 28, 202, 92);
    check_rect(&result.image, 18, 55, 48, 65);
    check_rect(&result.text, 54, 50, 94, 70);
    input.alignment = TKUI_TEXT_CENTER;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.image, 72, 55, 102, 65);
    check_rect(&result.text, 108, 50, 148, 70);
    input.alignment = TKUI_TEXT_RIGHT;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.image, 126, 55, 156, 65);
    check_rect(&result.text, 162, 50, 202, 70);
    input.placement = TKUI_BUTTON_IMAGE_RIGHT;
    input.alignment = TKUI_TEXT_LEFT;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.image, 64, 55, 94, 65);
    check_rect(&result.text, 18, 50, 58, 70);
    input.placement = TKUI_BUTTON_IMAGE_TOP;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.image, 23, 42, 53, 52);
    check_rect(&result.text, 18, 58, 58, 78);
    input.placement = TKUI_BUTTON_IMAGE_BOTTOM;
    input.alignment = TKUI_TEXT_RIGHT;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.image, 167, 68, 197, 78);
    check_rect(&result.text, 162, 42, 202, 62);
    /* Without a caption, gap does not participate; only the actual image is centered. */
    input.text_width = 0;
    input.text_height = 0;
    input.alignment = TKUI_TEXT_CENTER;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.image, 95, 55, 125, 65);
    CHECK(result.text.bottom == result.text.top);
}

/**
 * @brief Checks for font metrics, image reduction and MulDiv rounding.
 * @return Returns nothing; clipping when not enough height is available does not reduce the text size.
 */
static void test_compact(void)
{
    tkui_button_content_input input = { 0 };
    tkui_button_content_placement result;
    input.bounds.right = 200;
    input.bounds.bottom = 22;
    input.padding = 7;
    input.text_width = 40;
    input.text_height = 20;
    input.image_width = 30;
    input.image_height = 10;
    input.gap = 6;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.clip, 7, 1, 193, 21);
    CHECK(result.text.top == 1 && result.text.bottom == 21);
    input.bounds.bottom = 12;
    CHECK(tkui_core_button_content_layout(&input, &result));
    CHECK(result.clip.top == 0 && result.clip.bottom == 12);
    CHECK(result.text.top == -4 && result.text.bottom == 16);
    input.bounds.right = 11;
    input.bounds.bottom = 5;
    input.padding = 0;
    input.text_width = 5;
    input.text_height = 3;
    input.image_width = 13;
    input.image_height = 7;
    input.gap = 2;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.image, 0, 0, 9, 5);
    check_rect(&result.text, 11, 1, 11, 4);
    input.image_width = 3;
    input.image_height = 2;
    input.bounds.bottom = 1;
    input.text_width = 0;
    input.text_height = 0;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.image, 0, 0, 2, 1);
}

/**
 * @brief Checks for failure and saving of all result fields in case of incorrect input.
 * @param input Borrowed invalid input or NULL.
 * @return Returns nothing; canary is not changed on failure.
 */
static void expect_invalid(const tkui_button_content_input *input)
{
    tkui_button_content_placement result, saved;
    memset(&result, 0x5a, sizeof(result));
    saved = result;
    CHECK(!tkui_core_button_content_layout(input, &result));
    CHECK(!memcmp(&result, &saved, sizeof(result)));
}

/**
 * @brief Checks for empty geometry, incorrect settings and int32_t edges without signed overflow.
 * @return Returns nothing; negative coordinates are allowed, overflow is atomic.
 */
static void test_limits(void)
{
    tkui_button_content_input input = { 0 };
    tkui_button_content_placement result;
    CHECK(tkui_core_button_content_layout(&input, &result));
    check_rect(&result.clip, 0, 0, 0, 0);
    CHECK(!tkui_core_button_content_layout(&input, NULL));
    expect_invalid(NULL);
    input.padding = -1;
    expect_invalid(&input);
    input.padding = 0;
    input.placement = (tkui_button_image_placement)99;
    expect_invalid(&input);
    input.placement = TKUI_BUTTON_IMAGE_LEFT;
    input.alignment = (tkui_text_align)-1;
    expect_invalid(&input);
    input.alignment = TKUI_TEXT_LEFT;
    input.image_width = 1;
    expect_invalid(&input);
    input.image_width = 0;
    input.bounds.left = INT32_MIN;
    input.bounds.right = INT32_MAX;
    expect_invalid(&input);
    input.bounds.right = INT32_MIN + 100;
    input.bounds.top = INT32_MIN;
    input.bounds.bottom = INT32_MIN + 100;
    input.text_height = 200;
    input.text_width = 40;
    expect_invalid(&input);
    input.bounds.left = INT32_MAX - 100;
    input.bounds.top = INT32_MAX - 100;
    input.bounds.right = INT32_MAX;
    input.bounds.bottom = INT32_MAX;
    input.text_height = 20;
    input.image_width = INT_MAX;
    input.image_height = INT_MAX;
    input.gap = INT_MAX;
    input.alignment = TKUI_TEXT_RIGHT;
    CHECK(tkui_core_button_content_layout(&input, &result));
    CHECK(result.image.right <= INT32_MAX && result.image.bottom <= INT32_MAX);
    input.bounds.right = input.bounds.left - 1;
    expect_invalid(&input);
}

/**
 * @brief Checks independent menu/primary areas, DPI sizes, aliases and atomic failures.
 * @return Returns nothing; no memory is allocated, coordinates are checked against explicit expectations.
 */
static void test_parts(void)
{
    tkui_core_rect bounds = { 10, 20, 210, 60 };
    tkui_button_parts parts, previous;
    CHECK(tkui_core_button_parts_layout(&bounds, 32, &parts));
    check_rect(&parts.primary, 10, 20, 178, 60);
    check_rect(&parts.menu, 178, 20, 210, 60);
    CHECK(tkui_core_button_parts_layout(&bounds, 48, &parts));
    check_rect(&parts.primary, 10, 20, 162, 60);
    check_rect(&parts.menu, 162, 20, 210, 60);
    bounds.right = 26;
    CHECK(tkui_core_button_parts_layout(&bounds, 32, &parts));
    check_rect(&parts.primary, 10, 20, 10, 60);
    check_rect(&parts.menu, 10, 20, 26, 60);
    CHECK(tkui_core_button_parts_layout(&bounds, 0, &parts));
    check_rect(&parts.primary, 10, 20, 26, 60);
    check_rect(&parts.menu, 26, 20, 26, 60);
    bounds.right = bounds.left;
    CHECK(tkui_core_button_parts_layout(&bounds, INT_MAX, &parts));
    check_rect(&parts.primary, 10, 20, 10, 60);
    check_rect(&parts.menu, 10, 20, 10, 60);
    bounds.left = INT32_MIN;
    bounds.right = -1;
    CHECK(tkui_core_button_parts_layout(&bounds, INT_MAX, &parts));
    check_rect(&parts.primary, INT32_MIN, 20, INT32_MIN, 60);
    check_rect(&parts.menu, INT32_MIN, 20, -1, 60);
    bounds.left = INT32_MAX - 100;
    bounds.right = INT32_MAX;
    CHECK(tkui_core_button_parts_layout(&bounds, 32, &parts));
    check_rect(&parts.menu, INT32_MAX - 32, 20, INT32_MAX, 60);
    /* Alias is supported without reading the already overwritten half of the result. */
    CHECK(tkui_core_button_parts_layout(&parts.menu, 16, &parts));
    check_rect(&parts.primary, INT32_MAX - 32, 20, INT32_MAX - 16, 60);
    check_rect(&parts.menu, INT32_MAX - 16, 20, INT32_MAX, 60);
    previous = parts;
    CHECK(!tkui_core_button_parts_layout(NULL, 32, &parts));
    CHECK(!tkui_core_button_parts_layout(&bounds, -1, &parts));
    CHECK(!tkui_core_button_parts_layout(&bounds, 32, NULL));
    bounds.left = INT32_MIN;
    CHECK(!tkui_core_button_parts_layout(&bounds, 32, &parts));
    bounds.left = 10;
    bounds.right = 9;
    CHECK(!tkui_core_button_parts_layout(&bounds, 32, &parts));
    bounds.right = 10;
    bounds.bottom = 19;
    CHECK(!tkui_core_button_parts_layout(&bounds, 32, &parts));
    CHECK(!memcmp(&parts, &previous, sizeof(parts)));
}

/**
 * @brief Checks the overall layout of parts/images/captions without SDL, font and window resources.
 * @return 0 on success, otherwise 1; no memory and threads are created.
 */
int main(void)
{
    test_positions();
    test_compact();
    test_limits();
    test_parts();
    return failures ? 1 : 0;
}
