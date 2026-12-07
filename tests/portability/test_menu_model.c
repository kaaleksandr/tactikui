/** @file test_menu_model.c @brief Navigation, permanent ID, SUBMENU depth and radio scope without windows. */
#include <tactik/core/tkui_menu_model.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "../tkui_test_hooks.h"
#include <limits.h>

static int failures;

/**
 * @brief Record a failed check even when NDEBUG is defined.
 * @param condition Nonzero on success.
 * @param expression Borrowed checked expression; not NULL.
 * @param line The script line number.
 * @return Returns nothing; increases failures and writes stderr on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the condition once, preserving the source expression and row number. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/**
 * @brief Prepares a synthetic node without string/window resources.
 * @param node Mandatory modifiable entry.
 * @param parent Permanent parent ID or -1 for root.
 * @param kind Item type; enabled by default 1, checked by default 0.
 * @return Returns nothing; all missing links get -1.
 */
static void node_init(tkui_menu_node *node, int parent, tkui_menu_item_kind kind)
{
    memset(node, 0, sizeof(*node));
    node->parent = parent;
    node->alive = 1;
    node->item.kind = kind;
    node->item.enabled = 1;
    node->next_alive = node->previous_alive = -1;
    node->first_child = node->last_child = -1;
    node->next_sibling = node->previous_sibling = -1;
}

/**
 * @brief Checks deleted IDs, levels and wraps independently of the history of deleted records.
 * @return Returns nothing; uses only a local array without a heap.
 */
static void test_navigation(void)
{
    tkui_menu_model model;
    tkui_menu_node nodes[7];
    int index;
    tkui_core_menu_model_init(&model);
    CHECK(!model.items && !model.item_count && !model.item_capacity && !model.item_base &&
          !model.next_item_id && model.first_alive == -1 && model.last_alive == -1 &&
          model.first_root == -1 && model.last_root == -1);
    CHECK(!tkui_core_menu_has_item(NULL, 0) && !tkui_core_menu_has_item(&model, 0));
    CHECK(tkui_core_menu_next(&model, -1, -1, 1) == -1);
    CHECK(tkui_core_menu_parent_valid(&model, -1));
    CHECK(!tkui_core_menu_parent_valid(&model, -2));
    model.items = nodes;
    model.item_base = 100;
    model.next_item_id = 107;
    model.item_capacity = 7;
    model.item_count = 6;
    model.first_alive = model.first_root = 100;
    model.last_alive = 106;
    model.last_root = 104;
    for (index = 0; index < 7; ++index)
    {
        node_init(&nodes[index], -1, TKUI_MENU_COMMAND);
        nodes[index].next_alive = index == 6 ? -1 : 101 + index;
        nodes[index].previous_alive = index == 0 ? -1 : 99 + index;
    }
    nodes[1].alive = 0;
    nodes[0].next_alive = 102;
    nodes[2].previous_alive = 100;
    nodes[0].next_sibling = 102;
    nodes[2].previous_sibling = 100;
    nodes[2].next_sibling = 103;
    nodes[2].item.kind = TKUI_MENU_SEPARATOR;
    nodes[3].previous_sibling = 102;
    nodes[3].next_sibling = 104;
    nodes[3].item.enabled = 0;
    nodes[4].previous_sibling = 103;
    nodes[4].item.kind = TKUI_MENU_SUBMENU;
    nodes[4].first_child = 105;
    nodes[4].last_child = 106;
    nodes[5].parent = nodes[6].parent = 104;
    nodes[5].next_sibling = 106;
    nodes[6].previous_sibling = 105;
    CHECK(!tkui_core_menu_has_item(&model, 99) && !tkui_core_menu_has_item(&model, 101) &&
          !tkui_core_menu_has_item(&model, 107) && tkui_core_menu_has_item(&model, 106));
    CHECK(!tkui_core_menu_selectable(&model, 102) && !tkui_core_menu_selectable(&model, 103));
    CHECK(tkui_core_menu_next(&model, -1, -1, 1) == 100);
    CHECK(tkui_core_menu_next(&model, -1, 100, 1) == 104);
    CHECK(tkui_core_menu_next(&model, -1, 104, 1) == 100);
    CHECK(tkui_core_menu_next(&model, -1, 100, -1) == 104);
    CHECK(tkui_core_menu_next(&model, -1, 101, -1) == 104);
    CHECK(tkui_core_menu_next(&model, -1, 105, 1) == 100);
    CHECK(tkui_core_menu_next(&model, 104, -1, 1) == 105);
    CHECK(tkui_core_menu_next(&model, 104, 105, -1) == 106);
    CHECK(tkui_core_menu_parent_valid(&model, 104));
    CHECK(!tkui_core_menu_parent_valid(&model, 100));
    CHECK(tkui_core_menu_item_descends(&model, 105, 104));
    CHECK(tkui_core_menu_item_descends(&model, 104, 104));
    CHECK(!tkui_core_menu_item_descends(&model, 105, 100));
    CHECK(!tkui_core_menu_item_descends(&model, -1, 104));
    nodes[5].item.enabled = nodes[6].item.enabled = 0;
    CHECK(tkui_core_menu_next(&model, 104, -1, 1) == -1);
}

/**
 * @brief Checks the RADIO area of the parent/group checkbox, including disabled and deletion history.
 * @return Returns nothing; strings and user data are not affected.
 */
static void test_radio(void)
{
    tkui_menu_node nodes[5];
    tkui_menu_model model;
    int index;
    tkui_core_menu_model_init(&model);
    model.items = nodes;
    model.item_capacity = model.next_item_id = model.item_count = 5;
    model.first_alive = 0;
    model.last_alive = 4;
    for (index = 0; index < 5; ++index)
    {
        node_init(&nodes[index], -1, TKUI_MENU_RADIO);
        nodes[index].item.checked = 1;
        nodes[index].item.radio_group = 7;
        nodes[index].next_alive = index == 4 ? -1 : index + 1;
    }
    nodes[1].item.enabled = 0;
    nodes[2].parent = 99;
    nodes[3].item.radio_group = 8;
    nodes[4].item.kind = TKUI_MENU_CHECK;
    tkui_core_menu_radio_group(&model, 0);
    CHECK(nodes[0].item.checked && !nodes[1].item.checked && nodes[2].item.checked &&
          nodes[3].item.checked && nodes[4].item.checked);
    nodes[0].item.checked = 0;
    nodes[1].item.checked = 1;
    tkui_core_menu_radio_group(&model, 0);
    CHECK(nodes[1].item.checked);
    tkui_core_menu_radio_group(&model, 4);
    CHECK(nodes[1].item.checked);
}

/**
 * @brief Checks the maximum SUBMENU depth and fail for a loop in the parent chain.
 * @return It does not return anything; it does not create windows or allocate memory.
 */
static void test_depth(void)
{
    tkui_menu_model model;
    tkui_menu_node nodes[32];
    int index;
    tkui_core_menu_model_init(&model);
    model.items = nodes;
    model.item_capacity = model.next_item_id = model.item_count = 32;
    for (index = 0; index < 32; ++index)
    {
        node_init(&nodes[index], index - 1, TKUI_MENU_SUBMENU);
    }
    CHECK(tkui_core_menu_parent_valid(&model, 30));
    CHECK(!tkui_core_menu_parent_valid(&model, 31));
    nodes[0].parent = 3;
    CHECK(!tkui_core_menu_parent_valid(&model, 3));
    nodes[0].parent = -1;
    nodes[5].alive = 0;
    CHECK(!tkui_core_menu_parent_valid(&model, 10));
}

/**
 * @brief Checks CRT three-string copy, atomic OOM, and normalization properties.
 * @return It returns nothing; all own copies are released by the same TUI allocator.
 */
static void test_copy(void)
{
    tkui_menu_item source = tkui_menu_item_default(), copy, marker;
    wchar_t text[] = L"\u0416-\U0001F680", icon[] = L"*", shortcut[] = L"Ctrl+K";
    size_t attempt, baseline = tkui_test_live_allocations();
    int kind, succeeded = 0, data = 71;
    CHECK(source.kind == TKUI_MENU_COMMAND && source.enabled == 1 && !source.checked &&
          source.text && !source.text[0] && source.icon_text && !source.icon_text[0] &&
          source.shortcut_text && !source.shortcut_text[0] && !source.data);
    source.text = text;
    source.icon_text = icon;
    source.shortcut_text = shortcut;
    source.data = &data;
    source.enabled = -7;
    source.checked = 9;
    source.kind = TKUI_MENU_RADIO;
    marker = tkui_menu_item_default();
    for (attempt = 0; attempt < 4; ++attempt)
    {
        tkui_status status;
        memcpy(&copy, &marker, sizeof(copy));
        tkui_test_fail_allocations_after(attempt);
        status = tkui_core_menu_item_copy(&source, &copy);
        tkui_test_reset_allocations();
        if (status == TKUI_OK)
        {
            succeeded = 1;
            CHECK(copy.text != source.text && copy.icon_text != source.icon_text &&
                  copy.shortcut_text != source.shortcut_text && copy.data == &data &&
                  copy.enabled == 1 && copy.checked == 1);
            CHECK(!wcscmp(copy.text, text) && !wcscmp(copy.icon_text, icon) &&
                  !wcscmp(copy.shortcut_text, shortcut));
            text[0] = L'X';
            icon[0] = L'!';
            shortcut[0] = L'!';
            CHECK(copy.text[0] == L'\u0416' && copy.icon_text[0] == L'*' &&
                  copy.shortcut_text[0] == L'C');
            tkui_core_menu_item_dispose(&copy);
            CHECK(!copy.text && !copy.icon_text && !copy.shortcut_text && !copy.data && data == 71);
            tkui_core_menu_item_dispose(&copy);
            break;
        }
        CHECK(status == TKUI_ERROR_MEMORY && !memcmp(&copy, &marker, sizeof(copy)));
        CHECK(tkui_test_live_allocations() == baseline);
    }
    CHECK(succeeded);
    memcpy(&copy, &marker, sizeof(copy));
    CHECK(tkui_core_menu_item_copy(NULL, &copy) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_item_copy(&source, NULL) == TKUI_ERROR_ARGUMENT);
    source.kind = (tkui_menu_item_kind)-1;
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&copy, &marker, sizeof(copy)));
    for (kind = TKUI_MENU_COMMAND; kind <= TKUI_MENU_RADIO; ++kind)
    {
        source.kind = (tkui_menu_item_kind)kind;
        source.text = source.icon_text = source.shortcut_text = NULL;
        CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
        CHECK(copy.text && !copy.text[0] && copy.icon_text && !copy.icon_text[0] &&
              copy.shortcut_text && !copy.shortcut_text[0]);
        CHECK(copy.checked == (kind == TKUI_MENU_CHECK || kind == TKUI_MENU_RADIO));
        tkui_core_menu_item_dispose(&copy);
    }
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Adds a custom test point through public core model operations.
 * @param model Mandatory modifiable correct model.
 * @param parent SUBMENU ID or -1 for root.
 * @param kind Item type; RADIO is created checked to check for mutual exclusion.
 * @return New ID or -1 on error; the failed copy is released here.
 */
static int append(tkui_menu_model *model, int parent, tkui_menu_item_kind kind)
{
    tkui_menu_item source = tkui_menu_item_default(), copy;
    tkui_status status;
    int id = -1;
    source.kind = kind;
    source.text = L"\u0416-\U0001F680";
    source.checked = kind == TKUI_MENU_RADIO;
    status = tkui_core_menu_item_copy(&source, &copy);
    CHECK(status == TKUI_OK);
    if (status != TKUI_OK)
    {
        return -1;
    }
    status = tkui_core_menu_append_owned(model, parent, &copy, &id);
    CHECK(status == TKUI_OK);
    if (status != TKUI_OK)
    {
        tkui_core_menu_item_dispose(&copy);
    }
    else
    {
        CHECK(!copy.text && !copy.icon_text && !copy.shortcut_text && !copy.data);
    }
    return id;
}

/**
 * @brief Checks for actual ownership when append/replace/remove/clear and ID monotony.
 * @return Returns nothing; own strings/array are released, data is not released.
 */
static void test_mutations(void)
{
    tkui_menu_model model;
    tkui_menu_item source = tkui_menu_item_default(), copy;
    size_t baseline = tkui_test_live_allocations();
    int index, id = -1, data = 91;
    tkui_core_menu_model_init(&model);
    CHECK(append(&model, -1, TKUI_MENU_SUBMENU) == 0);
    CHECK(append(&model, 0, TKUI_MENU_SUBMENU) == 1);
    CHECK(append(&model, 1, TKUI_MENU_COMMAND) == 2);
    CHECK(append(&model, -1, TKUI_MENU_COMMAND) == 3);
    CHECK(append(&model, -1, TKUI_MENU_RADIO) == 4);
    CHECK(append(&model, -1, TKUI_MENU_RADIO) == 5);
    CHECK(append(&model, 0, TKUI_MENU_RADIO) == 6);
    CHECK(model.item_count == 7 && model.next_item_id == 7);
    CHECK(!model.items[4].item.checked && model.items[5].item.checked &&
          model.items[6].item.checked);
    source.kind = TKUI_MENU_RADIO;
    source.checked = 1;
    source.data = &data;
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
    CHECK(tkui_core_menu_replace_owned(&model, 3, &copy) == TKUI_ERROR_ARGUMENT);
    CHECK(copy.text && model.items[3].item.kind == TKUI_MENU_COMMAND);
    CHECK(tkui_core_menu_replace_owned(&model, 4, &copy) == TKUI_OK);
    CHECK(!copy.text && model.items[4].item.data == &data && model.items[4].item.checked &&
          !model.items[5].item.checked && model.items[6].item.checked);
    /* Deleting a branch first releases the parent, then uses the saved parent history. */
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_remove(&model, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(model.item_count == 5 && model.next_item_id == 7 && !model.items[1].alive &&
          !model.items[2].alive && model.items[0].first_child == 6 &&
          model.items[0].last_child == 6 && model.items[0].next_alive == 3 &&
          model.items[3].previous_alive == 0);
    CHECK(tkui_core_menu_remove(&model, 1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_remove(&model, 0) == TKUI_OK);
    CHECK(model.first_root == 3 && model.last_root == 5 && model.item_count == 3);
    CHECK(tkui_core_menu_remove(&model, 3) == TKUI_OK);
    CHECK(tkui_core_menu_remove(&model, 5) == TKUI_OK);
    CHECK(model.first_root == 4 && model.last_root == 4 && model.item_count == 1);
    CHECK(tkui_core_menu_remove(&model, 4) == TKUI_OK);
    CHECK(!model.items && !model.item_capacity && model.item_base == 7 && model.next_item_id == 7 &&
          model.first_alive == -1 && data == 91);
    CHECK(tkui_test_live_allocations() == baseline);
    for (index = 7; index < 71; ++index)
    {
        CHECK(append(&model, -1, TKUI_MENU_COMMAND) == index);
        CHECK(model.item_capacity <= 16 && model.item_count == 1);
        tkui_test_fail_allocations_after(0);
        tkui_core_menu_clear(&model);
        tkui_test_reset_allocations();
        CHECK(!model.items && model.item_base == index + 1 && model.next_item_id == index + 1);
        CHECK(tkui_test_live_allocations() == baseline);
    }
    model.item_base = model.next_item_id = INT_MAX;
    CHECK(tkui_core_menu_can_append(&model, -1) == TKUI_ERROR_MEMORY);
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, &id) == TKUI_ERROR_MEMORY);
    CHECK(id == -1 && copy.text && !model.items && model.next_item_id == INT_MAX);
    tkui_core_menu_item_dispose(&copy);
    tkui_core_menu_model_dispose(&model);
    tkui_core_menu_model_dispose(&model);
    CHECK(!model.next_item_id && model.item_base == 0 && model.first_alive == -1);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks rollback extension of first and filled array without losing item ownership.
 * @return Returns nothing; no system resources are required, all blocks are released.
 */
static void test_append_failures(void)
{
    tkui_menu_model model, previous;
    tkui_menu_item source = tkui_menu_item_default(), copy;
    tkui_menu_node nodes[16];
    size_t baseline = tkui_test_live_allocations(), live;
    int index, id = 91;
    tkui_core_menu_model_init(&model);
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
    memcpy(&previous, &model, sizeof(model));
    live = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, &id) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!memcmp(&model, &previous, sizeof(model)) && id == 91 && copy.text);
    CHECK(tkui_test_live_allocations() == live);
    CHECK(tkui_core_menu_append_owned(&model, 99, &copy, &id) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_append_owned(&model, -1, NULL, &id) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, &id) == TKUI_OK && id == 0);
    for (index = 1; index < 16; ++index)
    {
        CHECK(append(&model, -1, TKUI_MENU_COMMAND) == index);
    }
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
    memcpy(&previous, &model, sizeof(model));
    memcpy(nodes, model.items, sizeof(nodes));
    live = tkui_test_live_allocations();
    id = 91;
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, &id) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(id == 91 && copy.text && !memcmp(&model, &previous, sizeof(model)) &&
          !memcmp(nodes, model.items, sizeof(nodes)) && tkui_test_live_allocations() == live);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, &id) == TKUI_OK && id == 16);
    CHECK(model.item_count == 17 && model.items[15].next_sibling == 16 &&
          model.items[16].previous_sibling == 15);
    tkui_core_menu_model_dispose(&model);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks the preparation of the stable payload before CHECK/RADIO and the survival of the model removal.
 * @return Nothing returned; OOM does not change the mark/old payload, data is not released.
 */
static void test_commands(void)
{
    tkui_menu_model model;
    tkui_menu_item source = tkui_menu_item_default(), copy;
    tkui_menu_command command = { 0 }, previous;
    size_t baseline = tkui_test_live_allocations(), live;
    int id = -1, data = 71, invalid;
    tkui_core_menu_model_init(&model);
    source.kind = TKUI_MENU_CHECK;
    source.text = L"Action \u0416\U0001F680";
    source.command_id = 91;
    source.data = &data;
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, &id) == TKUI_OK && id == 0);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_command_prepare(&model, id, &command) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!command.text && !model.items[0].item.checked);
    CHECK(tkui_core_menu_command_prepare(&model, id, &command) == TKUI_OK);
    CHECK(command.item_id == 0 && command.command_id == 91 && command.data == &data &&
          !wcscmp(command.text, source.text) && command.text != model.items[0].item.text);
    CHECK(!model.items[0].item.checked);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_command_apply(&model, id) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(model.items[0].item.checked);
    CHECK(tkui_core_menu_command_apply(&model, id) == TKUI_OK && !model.items[0].item.checked);
    CHECK(append(&model, -1, TKUI_MENU_RADIO) == 1);
    CHECK(append(&model, -1, TKUI_MENU_RADIO) == 2);
    memcpy(&previous, &command, sizeof(command));
    live = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_command_prepare(&model, 1, &command) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!memcmp(&command, &previous, sizeof(command)) && tkui_test_live_allocations() == live &&
          !model.items[1].item.checked && model.items[2].item.checked);
    CHECK(tkui_core_menu_command_prepare(&model, 1, &command) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_command_apply(&model, 1) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(model.items[1].item.checked && !model.items[2].item.checked);
    CHECK(append(&model, -1, TKUI_MENU_SUBMENU) == 3);
    CHECK(append(&model, -1, TKUI_MENU_SEPARATOR) == 4);
    source.kind = TKUI_MENU_COMMAND;
    source.enabled = 0;
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, &id) == TKUI_OK && id == 5);
    memcpy(&previous, &command, sizeof(command));
    live = tkui_test_live_allocations();
    for (invalid = 3; invalid <= 5; ++invalid)
    {
        CHECK(tkui_core_menu_command_prepare(&model, invalid, &command) == TKUI_ERROR_ARGUMENT);
        CHECK(tkui_core_menu_command_apply(&model, invalid) == TKUI_ERROR_ARGUMENT);
    }
    CHECK(tkui_core_menu_command_prepare(&model, -1, &command) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_command_prepare(NULL, 0, &command) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_command_prepare(&model, 0, NULL) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_command_apply(NULL, 0) == TKUI_ERROR_ARGUMENT);
    CHECK(!memcmp(&command, &previous, sizeof(command)) && tkui_test_live_allocations() == live);
    tkui_core_menu_model_dispose(&model);
    CHECK(command.item_id == 1 && !wcscmp(command.text, L"\u0416-\U0001F680") && data == 71);
    tkui_core_menu_command_dispose(&command);
    tkui_core_menu_command_dispose(&command);
    tkui_core_menu_command_dispose(NULL);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Checks storage allocation before closing popup and append without further allocations.
 * @return Returns nothing; returns all of the own strings/array to baseline.
 */
static void test_prepare_append(void)
{
    tkui_menu_model model;
    tkui_menu_item source = tkui_menu_item_default(), copy;
    size_t baseline = tkui_test_live_allocations(), live;
    int id = -1;
    tkui_core_menu_model_init(&model);
    CHECK(tkui_core_menu_prepare_append(NULL, -1) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_item_copy(&source, &copy) == TKUI_OK);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_prepare_append(&model, -1) == TKUI_ERROR_MEMORY);
    tkui_test_reset_allocations();
    CHECK(!model.items && !model.next_item_id && !model.item_count);
    CHECK(tkui_core_menu_prepare_append(&model, -1) == TKUI_OK);
    CHECK(model.items && !model.next_item_id && !model.item_count);
    live = tkui_test_live_allocations();
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_append_owned(&model, -1, &copy, &id) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(id == 0 && model.next_item_id == 1 && tkui_test_live_allocations() == live);
    CHECK(tkui_core_menu_prepare_append(&model, 0) == TKUI_ERROR_ARGUMENT);
    tkui_core_menu_model_dispose(&model);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief It checks deep copy, ID with gaps, independent topology, and atomic OOM.
 * @return Returns nothing; all custom models return to the allocation baseline.
 */
static void test_clone(void)
{
    tkui_menu_model source, destination;
    tkui_menu_node *source_items;
    size_t baseline = tkui_test_live_allocations();
    int data = 71, attempt, succeeded = 0;
    tkui_core_menu_model_init(&source);
    tkui_core_menu_model_init(&destination);
    CHECK(append(&source, -1, TKUI_MENU_SUBMENU) == 0);
    CHECK(append(&source, 0, TKUI_MENU_COMMAND) == 1);
    CHECK(append(&source, -1, TKUI_MENU_COMMAND) == 2);
    CHECK(append(&source, -1, TKUI_MENU_RADIO) == 3);
    CHECK(tkui_core_menu_remove(&source, 2) == TKUI_OK);
    tkui_core_menu_node_at(&source, 1)->item.data = &data;
    tkui_core_menu_node_at(&source, 0)->bar_left = 17;
    CHECK(append(&destination, -1, TKUI_MENU_COMMAND) == 0);
    source_items = source.items;
    for (attempt = 0; attempt < 32 && !succeeded; ++attempt)
    {
        tkui_menu_node *previous_items = destination.items;
        const wchar_t *previous_text = destination.items[0].item.text;
        size_t live = tkui_test_live_allocations();
        tkui_status status;
        tkui_test_fail_allocations_after(attempt);
        status = tkui_core_menu_model_clone(&source, &destination);
        tkui_test_reset_allocations();
        CHECK(source.items == source_items && source.item_count == 3 && source.next_item_id == 4);
        CHECK(tkui_core_menu_has_item(&source, 0) && tkui_core_menu_has_item(&source, 1));
        CHECK(!tkui_core_menu_has_item(&source, 2) && tkui_core_menu_has_item(&source, 3));
        if (status != TKUI_OK)
        {
            CHECK(status == TKUI_ERROR_MEMORY);
            CHECK(tkui_test_live_allocations() == live);
            CHECK(destination.items == previous_items && destination.item_count == 1);
            CHECK(destination.items[0].item.text == previous_text);
            CHECK(!wcscmp(previous_text, L"\u0416-\U0001F680"));
        }
        else
        {
            succeeded = 1;
        }
    }
    CHECK(succeeded);
    if (succeeded)
    {
        int id;
        CHECK(destination.items != source.items && destination.item_count == source.item_count);
        CHECK(destination.item_base == source.item_base && destination.next_item_id == 4);
        CHECK(destination.item_capacity == source.item_capacity && destination.first_root == 0);
        CHECK(destination.items[0].bar_left == 17 && destination.items[0].first_child == 1);
        CHECK(destination.items[0].next_sibling == 3 && destination.items[1].parent == 0);
        CHECK(destination.items[1].item.data == &data);
        CHECK(destination.items[1].item.text != source.items[1].item.text);
        CHECK(!wcscmp(destination.items[1].item.text, source.items[1].item.text));
        CHECK(!tkui_core_menu_has_item(&destination, 2) && destination.items[3].item.checked);
        tkui_core_menu_model_dispose(&source);
        CHECK(tkui_core_menu_next(&destination, -1, 0, 1) == 3);
        CHECK(tkui_core_menu_remove(&destination, 0) == TKUI_OK);
        CHECK(!tkui_core_menu_has_item(&destination, 1) && destination.item_count == 1);
        id = append(&destination, -1, TKUI_MENU_COMMAND);
        CHECK(id == 4);
        tkui_test_fail_allocations_after(0);
        CHECK(tkui_core_menu_model_clone(&destination, &destination) == TKUI_OK);
        tkui_test_reset_allocations();
    }
    CHECK(tkui_core_menu_model_clone(NULL, &destination) == TKUI_ERROR_ARGUMENT);
    CHECK(tkui_core_menu_model_clone(&source, NULL) == TKUI_ERROR_ARGUMENT);
    tkui_core_menu_model_dispose(&source);
    tkui_core_menu_model_dispose(&destination);
    CHECK(tkui_test_live_allocations() == baseline && data == 71);
    /* Clear leaves the next persistent ID; an empty copy keeps that sequence. */
    CHECK(append(&source, -1, TKUI_MENU_COMMAND) == 0);
    tkui_core_menu_clear(&source);
    tkui_test_fail_allocations_after(0);
    CHECK(tkui_core_menu_model_clone(&source, &destination) == TKUI_OK);
    tkui_test_reset_allocations();
    CHECK(!destination.items && destination.item_base == 1 && destination.next_item_id == 1);
    CHECK(append(&destination, -1, TKUI_MENU_COMMAND) == 1);
    tkui_core_menu_model_dispose(&source);
    tkui_core_menu_model_dispose(&destination);
    CHECK(tkui_test_live_allocations() == baseline);
    CHECK(tkui_core_menu_prepare_append(&source, -1) == TKUI_OK);
    CHECK(tkui_core_menu_model_clone(&source, &destination) == TKUI_OK);
    CHECK(destination.items && destination.items != source.items);
    CHECK(destination.item_capacity == source.item_capacity && !destination.item_count);
    tkui_core_menu_model_dispose(&source);
    tkui_core_menu_model_dispose(&destination);
    CHECK(tkui_test_live_allocations() == baseline);
}

/**
 * @brief Runs scripts of the same model that is directly used by the native/SDL backend.
 * @return 0 on success, otherwise 1; all data is local and does not require release.
 */
int main(void)
{
    test_navigation();
    test_radio();
    test_depth();
    test_copy();
    test_mutations();
    test_append_failures();
    test_commands();
    test_prepare_append();
    test_clone();
    return failures ? 1 : 0;
}
