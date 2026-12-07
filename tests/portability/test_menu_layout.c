/** @file test_menu_layout.c @brief Popup/MenuBar: columns, rows, scroll and overflow. */
#include <tactik/core/tkui_menu_layout.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed expression; not NULL.
 * @param line The script line number.
 * @return Returns nothing; writes stderr and increases failures on failure.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the tested condition once with the source string. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Checks three different rows, common columns, and minimum scroll.
 * @return Returns nothing; the model contains only locally failed test records.
 */
static void test_geometry(void)
{
    tkui_menu_metrics_input input = { 16, 8, 4, 9, 8, 20, 20, 160 };
    tkui_menu_metrics metrics;
    tkui_menu_columns columns;
    tkui_menu_model model;
    tkui_menu_node nodes[3] = { 0 };
    tkui_core_rect bounds, marker = { 11, 12, 13, 14 };
    int index, top = 91;
    tkui_core_menu_model_init(&model);
    model.items = nodes;
    model.item_count = model.item_capacity = 3;
    model.item_base = 10;
    model.next_item_id = 13;
    for (index = 0; index < 3; ++index)
    {
        nodes[index].alive = 1;
        nodes[index].parent = -1;
    }
    nodes[1].item.kind = TKUI_MENU_SEPARATOR;
    nodes[2].item.kind = TKUI_MENU_SUBMENU;
    CHECK(tkui_core_menu_metrics_begin(&input, &metrics));
    CHECK(metrics.row_height == 32 && metrics.separator_height == 9 && metrics.icon_width == 24);
    CHECK(tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, 60, 30, 12, &nodes[0].popup_top));
    CHECK(tkui_core_menu_metrics_add(
        &metrics, TKUI_MENU_SEPARATOR, 999, 999, 999, &nodes[1].popup_top));
    CHECK(
        tkui_core_menu_metrics_add(&metrics, TKUI_MENU_SUBMENU, 100, 20, 40, &nodes[2].popup_top));
    CHECK(nodes[0].popup_top == 0 && nodes[1].popup_top == 32 && nodes[2].popup_top == 41);
    CHECK(tkui_core_menu_metrics_finish(&metrics));
    CHECK(metrics.width == 242 && metrics.height == 81 && metrics.content_height == 73 &&
          metrics.icon_width == 48 && metrics.shortcut_width == 50);
    CHECK(tkui_core_menu_row_rect(&model, &metrics, -1, 10, 0, &bounds));
    CHECK(bounds.left == 4 && bounds.right == 238 && bounds.top == 4 && bounds.bottom == 36);
    CHECK(tkui_core_menu_columns_rect(&metrics, &bounds, &columns));
    CHECK(columns.icon.left == 12 && columns.icon.right == 60 && columns.text.left == 60 &&
          columns.text.right == 160 && columns.shortcut.left == 160 &&
          columns.shortcut.right == 210 && columns.arrow.left == 210 &&
          columns.arrow.right == 230 && columns.text.top == 4 && columns.text.bottom == 36);
    CHECK(tkui_core_menu_row_rect(&model, &metrics, -1, 11, 0, &bounds));
    CHECK(bounds.top == 36 && bounds.bottom == 45);
    CHECK(tkui_core_menu_row_rect(&model, &metrics, -1, 12, 0, &bounds));
    CHECK(bounds.top == 45 && bounds.bottom == 77);
    metrics.height = 49;
    CHECK(tkui_core_menu_ensure_visible(&model, &metrics, -1, 12, 0, &top) && top == 32);
    top = 91;
    CHECK(tkui_core_menu_reveal_row(&metrics, TKUI_MENU_SUBMENU, 41, 0, &top) && top == 32);
    CHECK(tkui_core_menu_row_rect(&model, &metrics, -1, 12, top, &bounds));
    CHECK(bounds.top == 13 && bounds.bottom == 45);
    CHECK(tkui_core_menu_ensure_visible(&model, &metrics, -1, 12, top, &top) && top == 32);
    CHECK(tkui_core_menu_ensure_visible(&model, &metrics, -1, 10, top, &top) && top == 0);
    CHECK(tkui_core_menu_ensure_visible(&model, &metrics, -1, 12, 999, &top) && top == 32);
    CHECK(tkui_core_menu_row_rect(&model, &metrics, -1, 10, 32, &bounds));
    CHECK(bounds.top == -28 && bounds.bottom == 4);
    bounds = marker;
    CHECK(!tkui_core_menu_row_rect(&model, &metrics, 0, 10, 0, &bounds));
    CHECK(!memcmp(&bounds, &marker, sizeof(bounds)));
    nodes[0].alive = 0;
    CHECK(!tkui_core_menu_row_rect(&model, &metrics, -1, 10, 0, &bounds));
    nodes[0].alive = 1;
    nodes[0].popup_top = INT_MAX;
    CHECK(!tkui_core_menu_row_rect(&model, &metrics, -1, 10, 0, &bounds));
    CHECK(!memcmp(&bounds, &marker, sizeof(bounds)));
    nodes[0].popup_top = 0;
    metrics.width = 7;
    CHECK(!tkui_core_menu_row_rect(&model, &metrics, -1, 10, 0, &bounds));
    metrics.width = 242;
    metrics.height = 8;
    top = 91;
    CHECK(!tkui_core_menu_ensure_visible(&model, &metrics, -1, 10, 0, &top) && top == 91);
    CHECK(!tkui_core_menu_reveal_row(&metrics, TKUI_MENU_COMMAND, 0, 0, &top) && top == 91);
    CHECK(!tkui_core_menu_reveal_row(NULL, TKUI_MENU_COMMAND, 0, 0, &top) && top == 91);
}

/**
 * @brief Checks for atomic errors, minimum heights and absence of a fictitious shortcut gap.
 * @return Returns nothing; all checks are done without allocating memory or system resources.
 */
static void test_limits(void)
{
    tkui_menu_metrics_input input = { 16, 8, 4, 9, 8, 20, 20, 160 }, invalid;
    tkui_menu_metrics metrics, previous;
    int top = 91;
    CHECK(tkui_core_menu_metrics_begin(&input, &metrics));
    memcpy(&previous, &metrics, sizeof(metrics));
    invalid = input;
    invalid.padding = -1;
    CHECK(!tkui_core_menu_metrics_begin(&invalid, &metrics));
    invalid = input;
    invalid.font_height = INT_MAX;
    CHECK(!tkui_core_menu_metrics_begin(&invalid, &metrics));
    CHECK(!memcmp(&metrics, &previous, sizeof(metrics)));
    CHECK(!tkui_core_menu_metrics_begin(NULL, &metrics));
    CHECK(!tkui_core_menu_metrics_begin(&input, NULL));
    CHECK(!tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, -1, 0, 0, &top));
    CHECK(!tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, 0, 0, INT_MAX, &top));
    CHECK(!tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, 0, 0, 0, NULL));
    CHECK(!tkui_core_menu_metrics_add(&metrics, (tkui_menu_item_kind)-1, 0, 0, 0, &top));
    CHECK(!memcmp(&metrics, &previous, sizeof(metrics)) && top == 91);
    metrics.content_height = INT_MAX;
    memcpy(&previous, &metrics, sizeof(metrics));
    CHECK(!tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, 0, 0, 0, &top));
    CHECK(!memcmp(&metrics, &previous, sizeof(metrics)) && top == 91);
    CHECK(tkui_core_menu_metrics_begin(&input, &metrics));
    CHECK(tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, INT_MAX, 0, 0, &top));
    memcpy(&previous, &metrics, sizeof(metrics));
    CHECK(!tkui_core_menu_metrics_finish(&metrics));
    CHECK(!memcmp(&metrics, &previous, sizeof(metrics)));
    CHECK(tkui_core_menu_metrics_begin(&input, &metrics));
    CHECK(tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, 3, 0, 0, &top));
    CHECK(tkui_core_menu_metrics_finish(&metrics));
    CHECK(metrics.width == 160 && metrics.shortcut_width == 0);
    memcpy(&previous, &metrics, sizeof(metrics));
    CHECK(!tkui_core_menu_metrics_finish(&metrics));
    CHECK(!tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, 0, 0, 0, &top));
    CHECK(!memcmp(&metrics, &previous, sizeof(metrics)));
    memset(&input, 0, sizeof(input));
    CHECK(tkui_core_menu_metrics_begin(&input, &metrics));
    CHECK(metrics.row_height == 1 && metrics.separator_height == 1);
    CHECK(tkui_core_menu_metrics_add(&metrics, TKUI_MENU_COMMAND, 7, 0, 0, &top));
    CHECK(tkui_core_menu_metrics_finish(&metrics) && metrics.width == 7 && metrics.height == 1);
}

/**
 * @brief Checks for horizontal MenuBar prefix, empty headers and INT32 overflows.
 * @return Returns nothing; all metrics are local, display and allocator are not used.
 */
static void test_bar_geometry(void)
{
    tkui_menu_bar_metrics metrics, previous;
    tkui_core_rect owner = { 10, 20, 130, 50 }, result, marker = { 7, 8, 9, 10 };
    int left = -1, right = -1;
    CHECK(tkui_core_menu_bar_metrics_begin(16, 8, 4, &metrics));
    CHECK(metrics.width == 0 && metrics.height == 32);
    CHECK(tkui_core_menu_bar_metrics_add(&metrics, 30, &left, &right));
    CHECK(left == 0 && right == 50 && metrics.width == 50);
    CHECK(tkui_core_menu_bar_project_item(&owner, left, right, &result));
    CHECK(result.left == 10 && result.right == 60 && result.top == 20 && result.bottom == 50);
    CHECK(tkui_core_menu_bar_metrics_add(&metrics, 90, &left, &right));
    CHECK(left == 50 && right == 160 && metrics.width == 160);
    CHECK(tkui_core_menu_bar_project_item(&owner, left, right, &result));
    CHECK(result.left == 60 && result.right == 170);
    /* Viewport clipped renderer: full header does not change width due to window size. */
    CHECK(result.right > owner.right);
    CHECK(tkui_core_menu_bar_metrics_add(&metrics, INT_MAX, &left, &right));
    CHECK(left == 160 && right == INT_MAX && metrics.width == INT_MAX);
    CHECK(tkui_core_menu_bar_metrics_add(&metrics, 10, &left, &right));
    CHECK(left == INT_MAX && right == INT_MAX);
    CHECK(tkui_core_menu_bar_metrics_begin(0, 0, 0, &metrics));
    CHECK(metrics.height == 1);
    CHECK(tkui_core_menu_bar_metrics_add(&metrics, 0, &left, &right));
    CHECK(left == 0 && right == 0);
    CHECK(tkui_core_menu_bar_project_item(&owner, left, right, &result));
    CHECK(result.left == result.right);
    CHECK(tkui_core_menu_bar_metrics_begin(INT_MAX, INT_MAX, INT_MAX, &metrics));
    CHECK(metrics.height == INT_MAX);
    CHECK(tkui_core_menu_bar_metrics_add(&metrics, INT_MAX, &left, &right));
    CHECK(left == 0 && right == INT_MAX);
    previous = metrics;
    CHECK(!tkui_core_menu_bar_metrics_begin(-1, 0, 0, &metrics));
    CHECK(!memcmp(&metrics, &previous, sizeof(metrics)));
    CHECK(!tkui_core_menu_bar_metrics_begin(0, -1, 0, &metrics));
    CHECK(!tkui_core_menu_bar_metrics_begin(0, 0, -1, &metrics));
    CHECK(!tkui_core_menu_bar_metrics_begin(0, 0, 0, NULL));
    left = 17;
    right = 19;
    CHECK(!tkui_core_menu_bar_metrics_add(&metrics, -1, &left, &right));
    CHECK(left == 17 && right == 19 && !memcmp(&metrics, &previous, sizeof(metrics)));
    CHECK(!tkui_core_menu_bar_metrics_add(&metrics, 0, &left, &left));
    CHECK(!tkui_core_menu_bar_metrics_add(&metrics, 0, NULL, &right));
    result = marker;
    CHECK(!tkui_core_menu_bar_project_item(&owner, 0, INT_MAX, &result));
    CHECK(!memcmp(&result, &marker, sizeof(result)));
    CHECK(!tkui_core_menu_bar_project_item(&owner, -1, 10, &result));
    CHECK(!tkui_core_menu_bar_project_item(&owner, 20, 10, &result));
    owner.left = INT_MIN;
    owner.right = -1;
    CHECK(tkui_core_menu_bar_project_item(&owner, 0, INT_MAX, &result));
    CHECK(result.left == INT_MIN && result.right == -1);
    owner.right = INT_MAX;
    CHECK(!tkui_core_menu_bar_project_item(&owner, 0, 0, &result));
    owner.left = INT_MAX - 20;
    owner.right = INT_MAX;
    CHECK(tkui_core_menu_bar_project_item(&owner, 10, 20, &owner));
    CHECK(owner.left == INT_MAX - 10 && owner.right == INT_MAX);
}

/**
 * @brief Checks the general popup/MenuBar geometry against independent expected coordinates.
 * @return 0 on success, else 1; no resources to release.
 */
int main(void)
{
    test_geometry();
    test_limits();
    test_bar_geometry();
    return failures ? 1 : 0;
}
