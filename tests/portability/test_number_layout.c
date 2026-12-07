/** @file test_number_layout.c @brief Geometry and semi-open hit testing NumberBox. */
#include <tactik/core/tkui_number_layout.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Logs the mismatch without dependence on NDEBUG.
 * @param condition Nonzero on success.
 * @param line The test line number.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "number layout: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks widths when scaling, hidden buttons and compact field.
 * @return Returns nothing; geometry does not own resources.
 */
static void field(void)
{
    tkui_core_rect bounds = { 10, 20, 110, 51 }, down, up;
    const tkui_core_rect empty = { 0, 0, 0, 0 };
    int widths[] = { 28, 42, 56, 1000 };
    size_t index;
    for (index = 0; index < sizeof(widths) / sizeof(widths[0]); ++index)
    {
        int width = widths[index] < 50 ? widths[index] : 50;
        CHECK(tkui_core_number_buttons(
            &bounds, TKUI_NUMBER_SPIN_INLINE, widths[index], 0, &down, &up));
        CHECK(up.left == 110 - width && up.right == 110 && up.top == 20 && up.bottom == 51);
        CHECK(down.left == 110 - 2 * width && down.right == up.left);
        CHECK(tkui_core_number_hit(&down, &up, down.left, 20) == 0);
        CHECK(tkui_core_number_hit(&down, &up, up.left, 50) == 1);
        CHECK(tkui_core_number_hit(&down, &up, 110, 20) == -1);
        CHECK(tkui_core_number_hit(&down, &up, up.left, 51) == -1);
    }
    CHECK(tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_COMPACT, 28, 0, &down, &up));
    CHECK(!memcmp(&down, &empty, sizeof(down)) && up.left == 82);
    CHECK(tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_HIDDEN, 28, 0, &down, &up));
    CHECK(!memcmp(&down, &empty, sizeof(down)) && !memcmp(&up, &empty, sizeof(up)));
    bounds.right = 11;
    CHECK(tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_INLINE, 28, 0, &down, &up));
    CHECK(tkui_core_number_hit(&down, &up, 10, 20) == -1);
}

/**
 * @brief Checks for odd popup height, negative coordinates and full int32 range.
 * @return Returns nothing; overflow check is also performed under UBSan.
 */
static void popup_and_limits(void)
{
    tkui_core_rect bounds = { -10, -20, 30, 11 }, down, up;
    CHECK(tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_HIDDEN, 0, 1, &down, &up));
    CHECK(up.bottom == -5 && down.top == -5);
    CHECK(tkui_core_number_hit(&down, &up, -10, -6) == 1);
    CHECK(tkui_core_number_hit(&down, &up, -10, -5) == 0);
    CHECK(tkui_core_number_hit(&down, &up, 30, -5) == -1);
    bounds.left = bounds.top = INT32_MIN;
    bounds.right = bounds.bottom = INT32_MAX;
    CHECK(tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_INLINE, INT32_MAX, 0, &down, &up));
    CHECK(up.left == 0 && down.left == -INT32_MAX && down.right == 0);
    CHECK(tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_HIDDEN, 0, 1, &down, &up));
    CHECK(up.bottom == -1 && down.top == -1);
    CHECK(!tkui_core_number_buttons(NULL, TKUI_NUMBER_SPIN_INLINE, 28, 0, &down, &up));
    CHECK(!tkui_core_number_buttons(
        &bounds, (tkui_number_spin_button_placement)99, 28, 0, &down, &up));
    CHECK(!tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_INLINE, -1, 0, &down, &up));
    bounds.right = INT32_MIN;
    bounds.left = INT32_MAX;
    CHECK(!tkui_core_number_buttons(&bounds, TKUI_NUMBER_SPIN_INLINE, 28, 0, &down, &up));
    CHECK(tkui_core_number_hit(&down, &up, 0, 0) == -1);
    CHECK(tkui_core_number_hit(NULL, NULL, 0, 0) == -1);
}

/**
 * @brief Launches field checks and popup without window system.
 * @return 0 on success, otherwise 1.
 */
int main(void)
{
    field();
    popup_and_limits();
    return failures ? 1 : 0;
}
