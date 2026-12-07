/** @file test_validation_core.c @brief UTF-8/UTF-16 rules and a customizable snapshot form without GUI. */
#include <tactik/core/tkui_validation.h>
#include <stdio.h>
#include <string.h>

/** @brief Number of contract violations. */
static int failures;

/**
 * @brief Logs a violation with an expression and a string.
 * @param condition Nonzero on success.
 * @param expression Borrowing expression with zero; not NULL.
 * @param line Source line number of the check.
 * @return No return value. Increments failures on error.
 */
static void check(int condition, const char *expression, int line)
{
    if (!condition)
    {
        ++failures;
        fprintf(stderr, "%d: %s\n", line, expression);
    }
}

/** @brief Calculates the tested expression once. */
#define CHECK(expression) check((expression) != 0, #expression, __LINE__)

/** @brief A form node without GUI; the memory of all records is held by the script stack. */
typedef struct form_node
{
    tkui_core_tree_state state;
    int field, calls;
} form_node;

/** @brief The context of the intended tree changes from form check callbacks. */
typedef struct form_context
{
    form_node *nodes;
    int mutate, close_root;
    uint64_t reject_id, error_id;
} form_context;

/**
 * @brief Reads the current state of the stack node without referring to the window system.
 * @param node Borrowed form_node; not NULL.
 * @param state Required output of snapshot links/flags.
 * @param context Unused context; NULL is allowed.
 * @return Returns nothing; the tree is not changed.
 */
static void form_read(const void *node, tkui_core_tree_state *state, void *context)
{
    (void)context;
    *state = ((const form_node *)node)->state;
}

/** @brief Single test tree adapter, no shadow copy of links. */
static const tkui_core_tree form_tree = { form_read, NULL, NULL };

/**
 * @brief Filters fields by current inherited flags.
 * @param node Borrowed form_node; not NULL.
 * @param context Unused context; NULL is allowed.
 * @return 1 for available visible field, otherwise 0.
 */
static int form_candidate(const void *node, void *context)
{
    (void)context;
    return ((const form_node *)node)->field && tkui_core_tree_enabled(&form_tree, node) &&
           tkui_core_tree_visible(&form_tree, node, NULL, NULL);
}

/**
 * @brief Changes the tree from the first field check to simulate live backend callbacks.
 * @param node Borrowed valid form_node under script hold; not NULL.
 * @param context Borrowed form_context with stack nodes; not NULL.
 * @return VALIDATION for reject_id, IO for error_id, otherwise OK; can logically close root.
 */
static tkui_status form_validate(void *node, void *context)
{
    form_node *field = (form_node *)node;
    form_context *value = (form_context *)context;
    ++field->calls;
    if (value->mutate && field == &value->nodes[1])
    {
        value->nodes[0].state.links.last_child = &value->nodes[3];
        value->nodes[2].state.links.next = &value->nodes[3];
        value->nodes[3].state.links.parent = &value->nodes[0];
        value->nodes[2].state.enabled = 0;
    }
    if (value->close_root)
    {
        value->nodes[0].state.alive = 0;
    }
    return field->state.id == value->reject_id  ? TKUI_ERROR_VALIDATION
           : field->state.id == value->error_id ? TKUI_ERROR_IO
                                                : TKUI_OK;
}

/**
 * @brief Checks snapshot form, dynamic suitability, first ID and root removal without GUI.
 * @return Returns nothing; stack nodes are held until all callbacks are completed.
 */
static void test_form_snapshot(void)
{
    form_node nodes[4] = { 0 };
    form_context context = { nodes, 1, 0, 2, 0 };
    uint64_t invalid = 99;
    size_t index;
    for (index = 0; index < 4; ++index)
    {
        nodes[index].state.id = index + 1;
        nodes[index].state.alive = 1;
        nodes[index].state.enabled = 1;
        nodes[index].state.visible = 1;
        nodes[index].field = index != 0;
    }
    nodes[0].state.links.first_child = &nodes[1];
    nodes[0].state.links.last_child = &nodes[2];
    nodes[1].state.links.parent = &nodes[0];
    nodes[2].state.links.parent = &nodes[0];
    nodes[1].state.links.next = &nodes[2];
    CHECK(tkui_core_validate_form(
              &form_tree, &nodes[0], form_candidate, form_validate, &context, &invalid) ==
          TKUI_ERROR_VALIDATION);
    CHECK(invalid == 2 && nodes[1].calls == 1 && !nodes[2].calls && !nodes[3].calls);
    context.mutate = 0;
    context.reject_id = 0;
    CHECK(tkui_core_validate_form(
              &form_tree, &nodes[0], form_candidate, form_validate, &context, &invalid) == TKUI_OK);
    CHECK(!invalid && nodes[1].calls == 2 && !nodes[2].calls && nodes[3].calls == 1);
    context.error_id = 2;
    CHECK(tkui_core_validate_form(
              &form_tree, &nodes[0], form_candidate, form_validate, &context, &invalid) ==
          TKUI_ERROR_IO);
    CHECK(!invalid && nodes[3].calls == 1);
    nodes[0].state.visible = 0;
    CHECK(tkui_core_validate_form(
              &form_tree, &nodes[0], form_candidate, form_validate, &context, &invalid) == TKUI_OK);
    CHECK(!invalid && nodes[1].calls == 3);
    nodes[0].state.visible = 1;
    context.close_root = 1;
    context.error_id = 0;
    CHECK(tkui_core_validate_form(
              &form_tree, &nodes[0], form_candidate, form_validate, &context, &invalid) ==
          TKUI_ERROR_ARGUMENT);
    CHECK(!invalid && nodes[3].calls == 1);
    CHECK(tkui_core_validate_form(
              &form_tree, NULL, form_candidate, form_validate, &context, &invalid) ==
              TKUI_ERROR_ARGUMENT &&
          !invalid);
}

/**
 * @brief Compares the result of an ASCII value in two encodings with an independent expectation.
 * @param text Borrowed ASCII with zero up to 127 bytes; not NULL.
 * @param rules Borrowing agreed rules; not NULL.
 * @param expected The expected reason for failure is either NONE.
 * @return Returns nothing; the source text and rules are not changed.
 */
static void test_ascii(const char *text,
                       const tkui_text_validation_rules *rules,
                       tkui_text_validation_error expected)
{
    uint16_t wide[128];
    size_t index, length = strlen(text);
    tkui_text_validation_error error = TKUI_TEXT_VALIDATION_ERROR_UTF8;
    CHECK(length < 128);
    if (length >= 128)
    {
        return;
    }
    for (index = 0; index <= length; ++index)
    {
        wide[index] = (unsigned char)text[index];
    }
    CHECK(tkui_core_validate_utf8(text, rules, &error) == TKUI_OK && error == expected);
    CHECK(tkui_core_validate_utf16(wide, rules, &error) == TKUI_OK && error == expected);
}

/**
 * @brief Checks int32 boundaries, error order, optional input, and strict ASCII format.
 * @return Returns nothing; all data is local.
 */
static void test_numbers(void)
{
    tkui_text_validation_rules rules;
    const char *invalid[] = { "+", "-", " 1", "1 ", "1.0", "--1", "1e2", "0x10" };
    size_t index;
    tkui_text_validation_rules_init(&rules);
    rules.kind = TKUI_TEXT_VALIDATION_INTEGER;
    test_ascii("2147483647", &rules, TKUI_TEXT_VALIDATION_ERROR_NONE);
    test_ascii("-2147483648", &rules, TKUI_TEXT_VALIDATION_ERROR_NONE);
    test_ascii("2147483648", &rules, TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE);
    test_ascii("-2147483649", &rules, TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE);
    test_ascii("999999999999999999999999999999X", &rules, TKUI_TEXT_VALIDATION_ERROR_INTEGER);
    test_ascii("0000000000000000000000000000001", &rules, TKUI_TEXT_VALIDATION_ERROR_NONE);
    test_ascii("-0", &rules, TKUI_TEXT_VALIDATION_ERROR_NONE);
    for (index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        test_ascii(invalid[index], &rules, TKUI_TEXT_VALIDATION_ERROR_INTEGER);
    }
    rules.minimum_length = 5;
    test_ascii("1x", &rules, TKUI_TEXT_VALIDATION_ERROR_TOO_SHORT);
    test_ascii("", &rules, TKUI_TEXT_VALIDATION_ERROR_NONE);
    rules.required = 1;
    test_ascii("", &rules, TKUI_TEXT_VALIDATION_ERROR_REQUIRED);
    rules.minimum_length = 0;
    rules.integer_minimum = -10;
    rules.integer_maximum = 20;
    test_ascii("-10", &rules, TKUI_TEXT_VALIDATION_ERROR_NONE);
    test_ascii("+20", &rules, TKUI_TEXT_VALIDATION_ERROR_NONE);
    test_ascii("-11", &rules, TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE);
    test_ascii("21", &rules, TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE);
}

/**
 * @brief Checks for scalar length and incorrect sequences before length/number checks.
 * @return Returns nothing; the tables are not changed.
 */
static void test_unicode(void)
{
    const char *invalid[] = { "\xc0\xaf", "\xe0\x80\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80",
                              "\xe2\x82", "\x80",         "\xff" };
    const uint16_t valid[] = { 'e', 0x301, 0xd83d, 0xde80, 0 };
    const uint16_t invalid_wide[][3] = { { 0xd800, 0, 0 }, { 0xdc00, 0, 0 }, { 0xd800, 'a', 0 } };
    const char *text = "e\xcc\x81\xf0\x9f\x9a\x80";
    tkui_text_validation_rules rules;
    tkui_text_validation_error error;
    size_t index;
    tkui_text_validation_rules_init(&rules);
    rules.minimum_length = rules.maximum_length = 3;
    CHECK(tkui_core_validate_utf8(text, &rules, &error) == TKUI_OK && !error);
    CHECK(tkui_core_validate_utf16(valid, &rules, &error) == TKUI_OK && !error);
    rules.maximum_length = 2;
    rules.minimum_length = 0;
    CHECK(tkui_core_validate_utf8(text, &rules, &error) == TKUI_OK &&
          error == TKUI_TEXT_VALIDATION_ERROR_TOO_LONG);
    CHECK(tkui_core_validate_utf16(valid, &rules, &error) == TKUI_OK &&
          error == TKUI_TEXT_VALIDATION_ERROR_TOO_LONG);
    rules.minimum_length = rules.maximum_length = 100;
    for (index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        CHECK(tkui_core_validate_utf8(invalid[index], &rules, &error) == TKUI_OK &&
              error == TKUI_TEXT_VALIDATION_ERROR_UTF8);
    }
    for (index = 0; index < sizeof(invalid_wide) / sizeof(invalid_wide[0]); ++index)
    {
        CHECK(tkui_core_validate_utf16(invalid_wide[index], &rules, &error) == TKUI_OK &&
              error == TKUI_TEXT_VALIDATION_ERROR_UTF16);
    }
}

/**
 * @brief Checks rules/encodings, saving outputs on error, and changing form snapshot.
 * @return 0 if all tests are successful, otherwise 1.
 */
int main(void)
{
    tkui_text_validation_rules rules;
    tkui_text_validation_error error = TKUI_TEXT_VALIDATION_ERROR_REQUIRED;
    tkui_text_validation_rules_init(&rules);
    CHECK(tkui_core_validation_rules_valid(&rules));
    CHECK(!tkui_core_validation_rules_valid(NULL));
    CHECK(tkui_core_validate_utf8(NULL, &rules, &error) == TKUI_ERROR_ARGUMENT &&
          error == TKUI_TEXT_VALIDATION_ERROR_REQUIRED);
    CHECK(tkui_core_validate_utf8("", &rules, NULL) == TKUI_ERROR_ARGUMENT);
    rules.minimum_length = 3;
    rules.maximum_length = 2;
    CHECK(tkui_core_validate_utf8("abc", &rules, &error) == TKUI_ERROR_ARGUMENT &&
          error == TKUI_TEXT_VALIDATION_ERROR_REQUIRED);
    rules.maximum_length = 0;
    CHECK(tkui_core_validation_rules_valid(&rules));
    rules.kind = TKUI_TEXT_VALIDATION_INTEGER;
    rules.integer_minimum = 1;
    rules.integer_maximum = 0;
    CHECK(!tkui_core_validation_rules_valid(&rules));
    test_numbers();
    test_unicode();
    test_form_snapshot();
    return failures ? 1 : 0;
}
