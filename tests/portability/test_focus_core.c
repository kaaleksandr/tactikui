/**
 * @file test_focus_core.c
 * @brief Checks the policy and focus bypass without HWND, display, and system event loop.
 */
#include <tactik/core/tkui_focus.h>
#include <stdio.h>
#include <stdlib.h>

/** @brief A logical node of the test backend with Windows-independent links and flags. */
typedef struct focus_node
{
    struct focus_node *parent, *first, *last, *next;
    tkui_core_focus_state focus;
} focus_node;

/** @brief Number of contract violations detected. */
static int failures;

/**
 * @brief Registers a contract breach while allowing for the remaining cases to be reviewed.
 * @param condition Nonzero on success.
 * @param message Borrowed non-empty condition description with zero; not NULL.
 * @return Returns nothing; increases failures and writes an error to stderr on failure.
 */
static void require(int condition, const char *message)
{
    if (!condition)
    {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

/**
 * @brief Reads the connections and local flags of the host for general bypass of the tree.
 * @param value Borrowed active focus_node; not NULL.
 * @param state Required full-frame receiver.
 * @param context Not used; assume NULL.
 * @return It does not return anything; it does not change nodes or allocate memory.
 */
static void read_tree(const void *value, tkui_core_tree_state *state, void *context)
{
    const focus_node *node = (const focus_node *)value;
    (void)context;
    state->links.parent = node->parent;
    state->links.first_child = node->first;
    state->links.last_child = node->last;
    state->links.next = node->next;
    state->id = 1;
    state->alive = node->focus.alive;
    state->enabled = node->focus.enabled;
    state->visible = node->focus.visible;
}

/**
 * @brief Apply links to the test node when building the tree.
 * @param value Changeable active focus_node; not NULL.
 * @param links Full borrowed snapshot of links; not NULL.
 * @param context Not used; assume NULL.
 * @return Returns nothing; preserves local focus properties.
 */
static void write_tree(void *value, const tkui_core_tree_links *links, void *context)
{
    focus_node *node = (focus_node *)value;
    (void)context;
    node->parent = (focus_node *)links->parent;
    node->first = (focus_node *)links->first_child;
    node->last = (focus_node *)links->last_child;
    node->next = (focus_node *)links->next;
}

/** @brief One adapter serves all test trees without its own storage. */
static const tkui_core_tree tree = { read_tree, write_tree, NULL };

/**
 * @brief Adds inherited constraints to local focus properties.
 * @param value Borrowed active focus_node; not NULL.
 * @param state Required receiver of full accessibility snapshot.
 * @param context Not used; assume NULL.
 * @return Does not return anything; does not change the tree, focus, or local policy.
 */
static void read_focus(const void *value, tkui_core_focus_state *state, void *context)
{
    const focus_node *node = (const focus_node *)value;
    (void)context;
    *state = node->focus;
    state->enabled = tkui_core_tree_enabled(&tree, node);
    state->visible = tkui_core_tree_visible(&tree, node, NULL, NULL);
}

/**
 * @brief Creates an available node without links and with the specified autofocus policy.
 * @param policy Allowable policy value; NONE also leaves the program focus.
 * @return The focus_node value with live, visible and interactive state.
 */
static focus_node make_node(tkui_focus_policy policy)
{
    focus_node node = { 0 };
    node.focus.policy = policy;
    node.focus.alive = 1;
    node.focus.enabled = 1;
    node.focus.visible = 1;
    node.focus.focusable = 1;
    node.focus.tab_stop = 1;
    return node;
}

/**
 * @brief Checks the difference between explicit focus, Tab, and cursor clicks for each policy.
 * @return Returns nothing; errors found are added to failures.
 */
static void test_policy(void)
{
    focus_node node = make_node(TKUI_FOCUS_NONE);
    int policy;
    for (policy = TKUI_FOCUS_NONE; policy <= TKUI_FOCUS_STRONG; ++policy)
    {
        node.focus.policy = (tkui_focus_policy)policy;
        require(tkui_core_focus_policy_valid(node.focus.policy, 1), "interactive policy accepted");
        require(tkui_core_focus_policy_valid(node.focus.policy, 0) == (policy == TKUI_FOCUS_NONE),
                "passive component accepts only NONE");
        require(tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_PROGRAMMATIC),
                "explicit focus ignores automatic policy");
        require(tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_TAB) ==
                    ((policy & TKUI_FOCUS_TAB) != 0),
                "Tab follows the TAB policy bit");
        require(tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_POINTER) ==
                    ((policy & TKUI_FOCUS_CLICK) != 0),
                "pointer follows the CLICK policy bit");
    }
    node.focus.tab_stop = 0;
    require(!tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_TAB),
            "group member outside its representative is skipped by Tab");
    require(tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_PROGRAMMATIC) &&
                tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_POINTER),
            "Tab representative does not prohibit explicit or pointer focus");
    node.focus.policy = (tkui_focus_policy)4;
    require(!tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_PROGRAMMATIC),
            "unknown policy is rejected");
    require(!tkui_core_focus_policy_valid((tkui_focus_policy)-1, 1), "negative policy rejected");
    require(!tkui_core_focus_allowed(NULL, TKUI_CORE_FOCUS_TAB), "missing snapshot rejected");
    node.focus.policy = TKUI_FOCUS_STRONG;
    require(!tkui_core_focus_allowed(&node.focus, (tkui_core_focus_reason)99),
            "unknown focus reason rejected");
    node.focus.alive = 0;
    require(!tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_PROGRAMMATIC),
            "dead component cannot receive explicit focus");
    node.focus.alive = 1;
    node.focus.focusable = 0;
    require(!tkui_core_focus_allowed(&node.focus, TKUI_CORE_FOCUS_PROGRAMMATIC),
            "passive component cannot receive explicit focus");
}

/**
 * @brief Checks the cyclic order, intermediate inaccessible focus, and subtree boundaries.
 * @return Returns nothing; all nodes live until the check is complete.
 */
static void test_navigation(void)
{
    focus_node root = make_node(TKUI_FOCUS_NONE);
    focus_node first = make_node(TKUI_FOCUS_STRONG);
    focus_node skipped = make_node(TKUI_FOCUS_CLICK);
    focus_node last = make_node(TKUI_FOCUS_STRONG);
    focus_node foreign = make_node(TKUI_FOCUS_STRONG);
    root.focus.focusable = 0;
    require(tkui_core_tree_append(&tree, &root, &first), "attach first stop");
    require(tkui_core_tree_append(&tree, &root, &skipped), "attach skipped node");
    require(tkui_core_tree_append(&tree, &root, &last), "attach last stop");
    require(tkui_core_focus_next(&tree, &root, &first, 0, read_focus, NULL) == &last,
            "forward navigation skips CLICK-only nodes");
    require(tkui_core_focus_next(&tree, &root, &last, 1, read_focus, NULL) == &first,
            "reverse navigation skips CLICK-only nodes");
    require(tkui_core_focus_next(&tree, &root, &last, 0, read_focus, NULL) == &first,
            "forward wraps from last to first");
    require(tkui_core_focus_next(&tree, &root, &first, 1, read_focus, NULL) == &last,
            "reverse wraps from first to last");
    require(tkui_core_focus_next(&tree, &root, &skipped, 0, read_focus, NULL) == &last &&
                tkui_core_focus_next(&tree, &root, &skipped, 1, read_focus, NULL) == &first,
            "current ineligible node retains its position between stops");
    require(tkui_core_focus_next(&tree, &root, NULL, 0, read_focus, NULL) == &first &&
                tkui_core_focus_next(&tree, &root, NULL, 1, read_focus, NULL) == &last,
            "missing current focus selects the corresponding edge");
    require(tkui_core_focus_next(&tree, &root, &foreign, 0, read_focus, NULL) == &first &&
                tkui_core_focus_next(&tree, &root, &foreign, 1, read_focus, NULL) == &last,
            "foreign current focus does not escape root");
    require(tkui_core_focus_next(&tree, &first, &last, 0, read_focus, NULL) == &first,
            "root scope excludes siblings and includes its own stop");
    last.focus.tab_stop = 0;
    require(tkui_core_focus_next(&tree, &root, &first, 0, read_focus, NULL) == &first,
            "single group representative wraps to itself");
    first.focus.alive = 0;
    require(!tkui_core_focus_next(&tree, &root, &last, 0, read_focus, NULL),
            "no live eligible stops returns NULL");
    require(!tkui_core_focus_next(NULL, &root, NULL, 0, read_focus, NULL) &&
                !tkui_core_focus_next(&tree, NULL, NULL, 0, read_focus, NULL) &&
                !tkui_core_focus_next(&tree, &root, NULL, 0, NULL, NULL),
            "missing required adapters or scope returns NULL");
}

/**
 * @brief Checks the inheritance of hide and disconnect while preserving the order of neighboring branches.
 * @return Returns nothing; parent constraints do not change local properties of the children.
 */
static void test_ancestor_constraints(void)
{
    focus_node root = make_node(TKUI_FOCUS_NONE);
    focus_node branch = make_node(TKUI_FOCUS_NONE);
    focus_node nested = make_node(TKUI_FOCUS_STRONG);
    focus_node sibling = make_node(TKUI_FOCUS_STRONG);
    tkui_core_focus_state state;
    require(tkui_core_tree_append(&tree, &root, &branch), "attach branch");
    require(tkui_core_tree_append(&tree, &branch, &nested), "attach nested stop");
    require(tkui_core_tree_append(&tree, &root, &sibling), "attach outer stop");
    require(tkui_core_focus_next(&tree, &root, NULL, 0, read_focus, NULL) == &nested,
            "nested preorder stop comes before later sibling");
    branch.focus.visible = 0;
    require(tkui_core_focus_next(&tree, &root, NULL, 0, read_focus, NULL) == &sibling,
            "hidden ancestor removes its child from navigation");
    read_focus(&nested, &state, NULL);
    require(!tkui_core_focus_allowed(&state, TKUI_CORE_FOCUS_PROGRAMMATIC),
            "explicit focus also respects hidden ancestors");
    branch.focus.visible = 1;
    branch.focus.enabled = 0;
    require(tkui_core_focus_next(&tree, &root, NULL, 1, read_focus, NULL) == &sibling,
            "disabled ancestor removes its child from reverse navigation");
    read_focus(&nested, &state, NULL);
    require(!tkui_core_focus_allowed(&state, TKUI_CORE_FOCUS_POINTER),
            "pointer focus respects disabled ancestors");
    require(nested.focus.enabled && nested.focus.visible,
            "inherited restrictions do not rewrite local state");
    branch.focus.enabled = 1;
    require(tkui_core_focus_next(&tree, &root, &sibling, 0, read_focus, NULL) == &nested,
            "restoring ancestor returns its stop to the same preorder position");
}

/**
 * @brief Tests bypassing a deep branch without recursion and without crossing the root boundary.
 * @return Returns nothing; the selected test array is released before returning.
 */
static void test_deep_tree(void)
{
    const size_t count = 4096;
    focus_node *nodes = (focus_node *)calloc(count, sizeof(*nodes));
    size_t index;
    require(nodes != NULL, "allocate deep test tree");
    if (!nodes)
    {
        return;
    }
    for (index = 0; index < count; ++index)
    {
        nodes[index] = make_node(index == count - 1 ? TKUI_FOCUS_TAB : TKUI_FOCUS_NONE);
        if (index)
        {
            nodes[index].parent = &nodes[index - 1];
            nodes[index - 1].first = &nodes[index];
            nodes[index - 1].last = &nodes[index];
        }
    }
    require(tkui_core_focus_next(&tree, nodes, NULL, 0, read_focus, NULL) == &nodes[count - 1],
            "deep forward traversal reaches leaf without recursive calls");
    require(tkui_core_focus_next(&tree, nodes, &nodes[count - 1], 1, read_focus, NULL) ==
                &nodes[count - 1],
            "deep reverse traversal wraps to its single stop");
    free(nodes);
}

/**
 * @brief Runs independent focus checks and returns the result for CTest.
 * @return 0 after all tests are successful, otherwise 1; display and window system are not used.
 */
int main(void)
{
    test_policy();
    test_navigation();
    test_ancestor_constraints();
    test_deep_tree();
    return failures ? 1 : 0;
}
