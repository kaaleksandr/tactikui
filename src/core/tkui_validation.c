/** @file tkui_validation.c @brief Uniform Unicode/int32 rules and snapshot forms for both backends. */
#include "tkui_validation.h"
#include <string.h>

/**
 * @brief Checks the snapshot of the preorder fields, re-evaluating the current flags after each callback.
 * @param tree Borrowed adapter with read; not NULL.
 * @param root Borrowed live root under owner retention; not NULL.
 * @param candidate Required filter without mutations/user callbacks.
 * @param validate Mandatory field check with possible tree change.
 * @param context Borrowed common context callbacks; NULL allowed for adapters.
 * @param first_invalid Optional output of first fault ID, zero without failure.
 * @return OK, VALIDATION, MEMORY, ARGUMENT when removing root or validate code.
 */
tkui_status tkui_core_validate_form(const tkui_core_tree *tree,
                                    void *root,
                                    tkui_validation_candidate_fn candidate,
                                    tkui_validation_field_fn validate,
                                    void *context,
                                    uint64_t *first_invalid)
{
    void **fields = NULL, *node;
    size_t count = 0, index = 0;
    tkui_status result = TKUI_OK;
    if (first_invalid)
    {
        *first_invalid = 0;
    }
    if (!tree || !tree->read || !root || !candidate || !validate ||
        !tkui_core_tree_alive(tree, root))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (node = root; node; node = tkui_core_tree_next(tree, node, root))
    {
        if (candidate(node, context))
        {
            if (count == SIZE_MAX / sizeof(*fields))
            {
                return TKUI_ERROR_MEMORY;
            }
            ++count;
        }
    }
    if (count)
    {
        fields = (void **)tkui_alloc(count * sizeof(*fields));
        if (!fields)
        {
            return TKUI_ERROR_MEMORY;
        }
        for (node = root; node; node = tkui_core_tree_next(tree, node, root))
        {
            if (candidate(node, context))
            {
                fields[index] = node;
                ++index;
            }
        }
    }
    for (index = 0; index < count; ++index)
    {
        tkui_status status;
        if (!tkui_core_tree_alive(tree, root))
        {
            result = TKUI_ERROR_ARGUMENT;
            break;
        }
        node = fields[index];
        if (!candidate(node, context))
        {
            continue;
        }
        status = validate(node, context);
        if (!tkui_core_tree_alive(tree, root))
        {
            result = TKUI_ERROR_ARGUMENT;
            break;
        }
        if (status == TKUI_ERROR_VALIDATION)
        {
            if (first_invalid && !*first_invalid)
            {
                tkui_core_tree_state state;
                tree->read(node, &state, tree->context);
                *first_invalid = state.id;
            }
            result = TKUI_ERROR_VALIDATION;
        }
        else if (status != TKUI_OK)
        {
            result = status;
            break;
        }
    }
    tkui_free(fields);
    return result;
}

/** @brief Exactly one borrowed source is active; the offset is measured in its code units. */
typedef struct validation_input
{
    const unsigned char *utf8;
    const uint16_t *utf16;
    size_t offset;
} validation_input;

/**
 * @brief Initializes rules without restrictions with the full range signed int32.
 * @param rules The output is either a variable or NULL, which is ignored.
 * @return Returns nothing; no memory is allocated.
 */
void tkui_text_validation_rules_init(tkui_text_validation_rules *rules)
{
    if (rules)
    {
        memset(rules, 0, sizeof(*rules));
        rules->kind = TKUI_TEXT_VALIDATION_TEXT;
        rules->integer_minimum = INT32_MIN;
        rules->integer_maximum = INT32_MAX;
    }
}

/**
 * @brief Checks the type and order of restrictions.
 * @param rules Borrowing rules are either NULL.
 * @return 1 for consistency, otherwise 0; maximum_length == 0 means no limit.
 */
int tkui_core_validation_rules_valid(const tkui_text_validation_rules *rules)
{
    return rules && (!rules->maximum_length || rules->minimum_length <= rules->maximum_length) &&
           (rules->kind == TKUI_TEXT_VALIDATION_TEXT ||
            rules->kind == TKUI_TEXT_VALIDATION_INTEGER) &&
           (rules->kind != TKUI_TEXT_VALIDATION_INTEGER ||
            rules->integer_minimum <= rules->integer_maximum);
}

/**
 * @brief Reads one scalar without access for the terminating NUL.
 * @param input A variable borrowed source; not NULL, exactly one pointer is not NULL.
 * @param scalar Mandatory output of the scalar at result 1.
 * @return 1 for scalar, 0 for end, -1 for incorrect UTF-8/UTF-16 sequence.
 */
static int validation_read(validation_input *input, uint32_t *scalar)
{
    uint32_t value;
    if (input->utf16)
    {
        value = input->utf16[input->offset];
        if (!value)
        {
            return 0;
        }
        ++input->offset;
        if (value >= 0xd800 && value <= 0xdbff)
        {
            uint32_t low = input->utf16[input->offset];
            if (low < 0xdc00 || low > 0xdfff)
            {
                return -1;
            }
            ++input->offset;
            value = 0x10000 + ((value - 0xd800) << 10) + low - 0xdc00;
        }
        else if (value >= 0xdc00 && value <= 0xdfff)
        {
            return -1;
        }
    }
    else
    {
        unsigned count, index;
        value = input->utf8[input->offset];
        if (!value)
        {
            return 0;
        }
        count = value < 0x80 ? 1
                             : (value >= 0xc2 && value <= 0xdf
                                    ? 2
                                    : (value >= 0xe0 && value <= 0xef
                                           ? 3
                                           : (value >= 0xf0 && value <= 0xf4 ? 4 : 0)));
        if (!count)
        {
            return -1;
        }
        value &= count == 1 ? 0x7fu : (0x7fu >> count);
        ++input->offset;
        for (index = 1; index < count; ++index)
        {
            unsigned next = input->utf8[input->offset];
            if (next < 0x80 || next > 0xbf)
            {
                return -1;
            }
            ++input->offset;
            value = (value << 6) | (next & 0x3fu);
        }
        if ((count == 2 && value < 0x80) || (count == 3 && value < 0x800) ||
            (count == 4 && value < 0x10000) || value > 0x10ffff ||
            (value >= 0xd800 && value <= 0xdfff))
        {
            return -1;
        }
    }
    *scalar = value;
    return 1;
}

/**
 * @brief Parses ASCII-decimal integer, preserving format priority over overflow.
 * @param input A copy of the already checked Unicode source with offset == 0.
 * @param rules Borrowing agreed rules; not NULL.
 * @return NONE, INTEGER or INTEGER_RANGE; no localizations.
 */
static tkui_text_validation_error validation_integer(validation_input input,
                                                     const tkui_text_validation_rules *rules)
{
    uint32_t character, magnitude = 0, limit;
    int negative = 0, overflow = 0, present;
    int32_t value;
    present = validation_read(&input, &character);
    if (present == 1 && (character == '+' || character == '-'))
    {
        negative = character == '-';
        present = validation_read(&input, &character);
    }
    if (present != 1)
    {
        return TKUI_TEXT_VALIDATION_ERROR_INTEGER;
    }
    limit = negative ? UINT32_C(2147483648) : UINT32_C(2147483647);
    do
    {
        uint32_t digit;
        if (character < '0' || character > '9')
        {
            return TKUI_TEXT_VALIDATION_ERROR_INTEGER;
        }
        digit = character - '0';
        if (!overflow)
        {
            if (magnitude > (limit - digit) / 10u)
            {
                overflow = 1;
            }
            else
            {
                magnitude = magnitude * 10u + digit;
            }
        }
    }
    while (validation_read(&input, &character) == 1);
    if (overflow)
    {
        return TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE;
    }
    /* INT32_MIN is not allowed to be denied; module 2147483648 is processed separately. */
    value = negative && magnitude == UINT32_C(2147483648)
                ? INT32_MIN
                : (negative ? -(int32_t)magnitude : (int32_t)magnitude);
    return value < rules->integer_minimum || value > rules->integer_maximum
               ? TKUI_TEXT_VALIDATION_ERROR_INTEGER_RANGE
               : TKUI_TEXT_VALIDATION_ERROR_NONE;
}

/**
 * @brief Tests the value in a single order without saving the field state.
 * @param input Copy source with offset == 0.
 * @param rules Borrowing agreed rules; not NULL.
 * @return The first reason for failure is either NONE; the length is calculated in scalars.
 */
static tkui_text_validation_error validation_value(validation_input input,
                                                   const tkui_text_validation_rules *rules)
{
    validation_input cursor = input;
    size_t length = 0;
    uint32_t scalar;
    int read;
    while ((read = validation_read(&cursor, &scalar)) == 1)
    {
        ++length;
    }
    if (read < 0)
    {
        return input.utf16 ? TKUI_TEXT_VALIDATION_ERROR_UTF16 : TKUI_TEXT_VALIDATION_ERROR_UTF8;
    }
    if (!length)
    {
        return rules->required ? TKUI_TEXT_VALIDATION_ERROR_REQUIRED
                               : TKUI_TEXT_VALIDATION_ERROR_NONE;
    }
    if (length < rules->minimum_length)
    {
        return TKUI_TEXT_VALIDATION_ERROR_TOO_SHORT;
    }
    if (rules->maximum_length && length > rules->maximum_length)
    {
        return TKUI_TEXT_VALIDATION_ERROR_TOO_LONG;
    }
    return rules->kind == TKUI_TEXT_VALIDATION_INTEGER ? validation_integer(input, rules)
                                                       : TKUI_TEXT_VALIDATION_ERROR_NONE;
}

/**
 * @brief Checks UTF-8 snapshot without widget bindings and callbacks.
 * @param text Borrowing string with zero; not NULL.
 * @param rules Borrowing agreed rules; not NULL.
 * @param error A mandatory cause output, retained if the argument is incorrect.
 * @return OK with reason in error or ARGUMENT; no allocations.
 */
tkui_status tkui_core_validate_utf8(const char *text,
                                    const tkui_text_validation_rules *rules,
                                    tkui_text_validation_error *error)
{
    validation_input input = { (const unsigned char *)text, NULL, 0 };
    if (!text || !error || !tkui_core_validation_rules_valid(rules))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *error = validation_value(input, rules);
    return TKUI_OK;
}

/**
 * @brief Checks the 16-bit UTF-16 snapshot with the same rules algorithm.
 * @param text Borrowing code units with zero; not NULL.
 * @param rules Borrowing agreed rules; not NULL.
 * @param error A mandatory cause output, retained if the argument is incorrect.
 * @return OK with reason in error or ARGUMENT; no allocations.
 */
tkui_status tkui_core_validate_utf16(const uint16_t *text,
                                     const tkui_text_validation_rules *rules,
                                     tkui_text_validation_error *error)
{
    validation_input input = { NULL, text, 0 };
    if (!text || !error || !tkui_core_validation_rules_valid(rules))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *error = validation_value(input, rules);
    return TKUI_OK;
}
