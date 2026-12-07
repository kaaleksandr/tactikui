/** @file test_toolbar_input.c @brief The order of the keyboard group Toolbar without display. */
#include <tactik/core/tkui_toolbar_input.h>
#include <stdio.h>
#include <string.h>

/** @brief The test backend has the only state of the node without window resources. */
struct tkui_widget
{
    tkui_widget_state state;
};

/** @brief Local focus permissions and number of adapter calls. */
typedef struct focus_fixture
{
    unsigned mask;
    int calls;
} focus_fixture;

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param line The number of the row to check.
 * @return No return value. Increments failures if the assertion fails.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "toolbar input: %d\n", line);
        ++failures;
    }
}

#define CHECK(condition) check(!!(condition), __LINE__)

/**
 * @brief Provides the unique state of the test node.
 * @param node Borrowed child, not NULL.
 * @param context Unused. May be NULL.
 * @return The borrowed state of the node before the workaround is completed.
 */
static tkui_widget_state *read_state(tkui_widget *node, void *context)
{
    (void)context;
    return &node->state;
}

/**
 * @brief Tests the button availability against the independent mask of the test backend.
 * @param node Borrowed child with ID 1..5, not NULL.
 * @param context Borrowed focus_fixture at bypass time, not NULL.
 * @return 1 for available ID, otherwise 0; the call is logged without changing the tree.
 */
static int available(tkui_widget *node, void *context)
{
    focus_fixture *fixture = (focus_fixture *)context;
    ++fixture->calls;
    CHECK(node->state.id >= 1 && node->state.id <= 5);
    return (fixture->mask & (1u << (node->state.id - 1))) != 0;
}

/**
 * @brief Checks all accessibility masks, saved focus, and original targets, including the enemy target.
 * @return Returns nothing; the reference is an independent array of visual order.
 */
static void exhaustive_cases(void)
{
    tkui_widget children[5], outside;
    tkui_widget_state toolbar, before;
    int overflow, mask, remembered, current, command, index;
    /* The service button is checked in each position of the logical list. */
    for (overflow = 0; overflow < 5; ++overflow)
    {
        memset(&toolbar, 0, sizeof(toolbar));
        memset(children, 0, sizeof(children));
        memset(&outside, 0, sizeof(outside));
        toolbar.kind = TKUI_TOOL_BAR;
        toolbar.first_child = children;
        toolbar.tool_bar.overflow_button_id = (tkui_widget_id)(overflow + 1);
        for (index = 0; index < 5; ++index)
        {
            children[index].state.id = (tkui_widget_id)(index + 1);
            children[index].state.kind = TKUI_BUTTON;
            children[index].state.tool_bar.internal = index == overflow;
            children[index].state.next = index < 4 ? &children[index + 1] : NULL;
        }
        for (mask = 0; mask < 32; ++mask)
        {
            tkui_widget *order[5], *tab = NULL;
            int count = 0;
            focus_fixture fixture = { (unsigned)mask, 0 };
            for (index = 0; index < 5; ++index)
            {
                if (index != overflow && (mask & (1 << index)))
                {
                    order[count++] = &children[index];
                }
            }
            if (mask & (1 << overflow))
            {
                order[count++] = &children[overflow];
            }
            if (count)
            {
                tab = order[0];
            }
            for (remembered = 0; remembered < 7; ++remembered)
            {
                tkui_widget *expected = tab;
                toolbar.tool_bar.focus_id = (tkui_widget_id)remembered;
                before = toolbar;
                for (index = 0; index < count; ++index)
                {
                    if (order[index]->state.id == toolbar.tool_bar.focus_id)
                    {
                        expected = order[index];
                    }
                }
                CHECK(tkui_core_toolbar_tab_target(&toolbar, read_state, available, &fixture) ==
                      expected);
                CHECK(!memcmp(&toolbar, &before, sizeof(toolbar)));
            }
            for (current = -1; current < 6; ++current)
            {
                tkui_widget *origin = current < 0   ? NULL
                                      : current < 5 ? &children[current]
                                                    : &outside;
                int position = -1;
                for (index = 0; index < count; ++index)
                {
                    if (order[index] == origin)
                    {
                        position = index;
                    }
                }
                for (command = TKUI_TOOLBAR_NAV_HOME; command <= TKUI_TOOLBAR_NAV_NEXT; ++command)
                {
                    tkui_widget *expected = NULL;
                    if (count)
                    {
                        int target = 0;
                        if (command == TKUI_TOOLBAR_NAV_END)
                        {
                            target = count - 1;
                        }
                        else if (command == TKUI_TOOLBAR_NAV_PREVIOUS)
                        {
                            target = position <= 0 ? count - 1 : position - 1;
                        }
                        else if (command == TKUI_TOOLBAR_NAV_NEXT)
                        {
                            target = (position + 1) % count;
                        }
                        expected = order[target];
                    }
                    before = toolbar;
                    CHECK(tkui_core_toolbar_focus_target(&toolbar,
                                                         origin,
                                                         (tkui_toolbar_navigation)command,
                                                         read_state,
                                                         available,
                                                         &fixture) == expected);
                    CHECK(!memcmp(&toolbar, &before, sizeof(toolbar)));
                }
            }
            CHECK(fixture.calls > 0);
        }
    }
}

/**
 * @brief Checks for empty panel, missing service ID and invalid arguments without callbacks.
 * @return Returns nothing; error requests are not sent to adapters.
 */
static void boundary_cases(void)
{
    tkui_widget child;
    tkui_widget_state toolbar;
    focus_fixture fixture = { 1, 0 };
    memset(&toolbar, 0, sizeof(toolbar));
    memset(&child, 0, sizeof(child));
    toolbar.kind = TKUI_TOOL_BAR;
    CHECK(!tkui_core_toolbar_tab_target(&toolbar, read_state, available, &fixture));
    CHECK(!tkui_core_toolbar_focus_target(
        &toolbar, NULL, TKUI_TOOLBAR_NAV_HOME, read_state, available, &fixture));
    CHECK(fixture.calls == 0);
    toolbar.first_child = &child;
    child.state.id = 1;
    toolbar.tool_bar.overflow_button_id = 99;
    CHECK(!tkui_core_toolbar_tab_target(NULL, read_state, available, &fixture));
    CHECK(!tkui_core_toolbar_tab_target(&toolbar, NULL, available, &fixture));
    CHECK(!tkui_core_toolbar_tab_target(&toolbar, read_state, NULL, &fixture));
    CHECK(!tkui_core_toolbar_focus_target(
        NULL, NULL, TKUI_TOOLBAR_NAV_HOME, read_state, available, &fixture));
    CHECK(!tkui_core_toolbar_focus_target(
        &toolbar, NULL, TKUI_TOOLBAR_NAV_HOME, NULL, available, &fixture));
    CHECK(!tkui_core_toolbar_focus_target(
        &toolbar, NULL, TKUI_TOOLBAR_NAV_HOME, read_state, NULL, &fixture));
    CHECK(!tkui_core_toolbar_focus_target(
        &toolbar, NULL, (tkui_toolbar_navigation)-1, read_state, available, &fixture));
    CHECK(!tkui_core_toolbar_focus_target(
        &toolbar, NULL, (tkui_toolbar_navigation)4, read_state, available, &fixture));
    toolbar.kind = TKUI_COLUMN_LAYOUT;
    CHECK(!tkui_core_toolbar_tab_target(&toolbar, read_state, available, &fixture));
    CHECK(!tkui_core_toolbar_focus_target(
        &toolbar, NULL, TKUI_TOOLBAR_NAV_HOME, read_state, available, &fixture));
    CHECK(fixture.calls == 0);
    toolbar.kind = TKUI_TOOL_BAR;
    CHECK(tkui_core_toolbar_focus_target(
              &toolbar, NULL, TKUI_TOOLBAR_NAV_END, read_state, available, &fixture) == &child);
}

/**
 * @brief Runs Toolbar focus checks without display and system libraries.
 * @return 0 if all checks are successful, 1 if contract is breached.
 */
int main(void)
{
    exhaustive_cases();
    boundary_cases();
    return failures ? 1 : 0;
}
