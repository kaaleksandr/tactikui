/** @file tkui_code_syntax_rules.c @brief Copyable lexical rules of own highlighting. */
#include "tkui_code_syntax_rules.h"
#include "tkui_unicode_internal.h"
#include "tkui_code_token_internal.h"
#include <stdlib.h>
#include <string.h>

/** @brief A copy of the rule with pre-calculated lengths of separators. */
typedef struct owned_rule
{
    tkui_code_syntax_rule rule;
    size_t start_size, end_size;
} owned_rule;

/** @brief The unchangeable workflow context owns all the rows. */
typedef struct rule_set
{
    owned_rule *items;
    size_t count;
} rule_set;

/**
 * @brief Checks the byte of the identifier without dependence on locale.
 * @param c Byte of verified UTF-8.
 * @return Non-zero value for letters, numbers, underscores, and non-ASCII bytes.
 */
static int word_byte(unsigned char c)
{
    return c == '_' || c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9');
}

/**
 * @brief Checks for a non-empty string of strict UTF-8.
 * @param text A borrowed string with zero or NULL.
 * @return 1 for a valid non-empty string, otherwise 0.
 */
static int valid_literal(const char *text)
{
    size_t pos = 0, size;
    if (!text || !*text)
    {
        return 0;
    }
    size = strlen(text);
    while (pos < size)
    {
        uint32_t scalar;
        size_t bytes =
            tkui_utf8_decode_scalar((const unsigned char *)text + pos, size - pos, &scalar);
        if (!bytes)
        {
            return 0;
        }
        pos += bytes;
    }
    return 1;
}

/**
 * @brief Checks the combination of mode, separators, and flags of the rule.
 * @param rule Borrowed rule, not NULL.
 * @return 1 for a valid rule, otherwise 0.
 */
static int valid_rule(const tkui_code_syntax_rule *rule)
{
    const unsigned allowed =
        TKUI_CODE_SYNTAX_IGNORE_CASE | TKUI_CODE_SYNTAX_MULTILINE | TKUI_CODE_SYNTAX_NESTED;
    if (rule->match < TKUI_CODE_SYNTAX_WORD || rule->match > TKUI_CODE_SYNTAX_NUMBER ||
        !tkui_code_token_kind_valid(rule->token) || (rule->flags & ~allowed) ||
        (unsigned char)rule->escape >= 0x80 || rule->escape == '\r' || rule->escape == '\n')
    {
        return 0;
    }
    if (rule->match == TKUI_CODE_SYNTAX_NUMBER)
    {
        return !rule->start && !rule->end && !rule->flags && !rule->escape;
    }
    if (!valid_literal(rule->start))
    {
        return 0;
    }
    if (rule->match == TKUI_CODE_SYNTAX_REGION)
    {
        return valid_literal(rule->end) &&
               (!(rule->flags & TKUI_CODE_SYNTAX_NESTED) || strcmp(rule->start, rule->end) != 0);
    }
    if (rule->end || rule->escape || (rule->flags & ~TKUI_CODE_SYNTAX_IGNORE_CASE))
    {
        return 0;
    }
    if (rule->match == TKUI_CODE_SYNTAX_WORD)
    {
        const unsigned char *p = (const unsigned char *)rule->start;
        if (*p >= '0' && *p <= '9')
        {
            return 0;
        }
        while (*p)
        {
            if (!word_byte(*p++))
            {
                return 0;
            }
        }
    }
    return 1;
}

/**
 * @brief Creates a possessive copy of the string.
 * @param text A borrowed string with zero, not NULL.
 * @return Copy for free or NULL when memory is short.
 */
static char *copy_literal(const char *text)
{
    size_t size = strlen(text) + 1;
    char *copy = (char *)malloc(size);
    if (copy)
    {
        memcpy(copy, text, size);
    }
    return copy;
}

/* The public contracts for the module are listed in tkui_code_syntax_rules.h. */
void tkui_code_rules_destroy(void *context)
{
    rule_set *set = (rule_set *)context;
    if (set)
    {
        size_t i;
        for (i = 0; i < set->count; ++i)
        {
            free((void *)set->items[i].rule.start);
            free((void *)set->items[i].rule.end);
        }
        free(set->items);
        free(set);
    }
}

tkui_status tkui_code_rules_copy(const tkui_code_syntax_rule *rules, size_t count, void **context)
{
    rule_set *set;
    size_t i;
    *context = NULL;
    if ((!rules && count) || count > SIZE_MAX / sizeof(owned_rule))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    /* First, we check the entire array so that the wrong settings do not start the stream. */
    for (i = 0; i < count; ++i)
    {
        if (!valid_rule(&rules[i]))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    set = (rule_set *)calloc(1, sizeof(*set));
    if (!set)
    {
        return TKUI_ERROR_MEMORY;
    }
    set->items = count ? (owned_rule *)calloc(count, sizeof(*set->items)) : NULL;
    if (count && !set->items)
    {
        free(set);
        return TKUI_ERROR_MEMORY;
    }
    set->count = count;
    for (i = 0; i < count; ++i)
    {
        owned_rule *item = &set->items[i];
        item->rule = rules[i];
        item->rule.start = rules[i].start ? copy_literal(rules[i].start) : NULL;
        item->rule.end = rules[i].end ? copy_literal(rules[i].end) : NULL;
        if ((rules[i].start && !item->rule.start) || (rules[i].end && !item->rule.end))
        {
            tkui_code_rules_destroy(set);
            return TKUI_ERROR_MEMORY;
        }
        item->start_size = item->rule.start ? strlen(item->rule.start) : 0;
        item->end_size = item->rule.end ? strlen(item->rule.end) : 0;
    }
    *context = set;
    return TKUI_OK;
}

/**
 * @brief Matches the separator without reading at the end of the snapshot.
 * @param text Borrowed snapshot, not NULL.
 * @param length Length of the image in bytes.
 * @param pos Position from zero to length.
 * @param literal Non-empty separator, not NULL.
 * @param size The number of bytes in literal.
 * @param flags IGNORE_CASE includes the ASCII-only case wrapping.
 * @return 1 if match, otherwise 0.
 */
static int matches(
    const char *text, size_t length, size_t pos, const char *literal, size_t size, unsigned flags)
{
    size_t i;
    if (size > length - pos)
    {
        return 0;
    }
    for (i = 0; i < size; ++i)
    {
        unsigned char a = (unsigned char)text[pos + i];
        unsigned char b = (unsigned char)literal[i];
        if (flags & TKUI_CODE_SYNTAX_IGNORE_CASE)
        {
            if (a >= 'A' && a <= 'Z')
            {
                a = (unsigned char)(a + ('a' - 'A'));
            }
            if (b >= 'A' && b <= 'Z')
            {
                b = (unsigned char)(b + ('a' - 'A'));
            }
        }
        if (a != b)
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Checks the digit of the given base.
 * @param c The ASCII byte of the source.
 * @param base Ground 2, 10 or 16.
 * @return A non-zero value for the valid number.
 */
static int base_digit(char c, unsigned base)
{
    return (c >= '0' && c <= '9' && (unsigned)(c - '0') < base) ||
           (base == 16 && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')));
}

/**
 * @brief Finds a number with a base, fractional part and decimal exponent.
 * @param text A zero snapshot, not NULL.
 * @param length Size of the image in bytes.
 * @param start Position strictly to length.
 * @return The first byte after a number or start if no number is given.
 */
static size_t number_end(const char *text, size_t length, size_t start)
{
    size_t pos = start;
    unsigned base = 10;
    if (!base_digit(text[pos], 10) &&
        !(text[pos] == '.' && pos + 1 < length && base_digit(text[pos + 1], 10)))
    {
        return start;
    }
    if (length - pos >= 3 && text[pos] == '0')
    {
        char marker = text[pos + 1];
        unsigned candidate = marker == 'x' || marker == 'X'   ? 16
                             : marker == 'b' || marker == 'B' ? 2
                                                              : 10;
        if (candidate != 10 && base_digit(text[pos + 2], candidate))
        {
            base = candidate;
            pos += 2;
        }
    }
    while (pos < length && (base_digit(text[pos], base) ||
                            (text[pos] == '_' && pos > start && pos + 1 < length &&
                             base_digit(text[pos - 1], base) && base_digit(text[pos + 1], base))))
    {
        ++pos;
    }
    if (base == 10 && pos + 1 < length && text[pos] == '.' && base_digit(text[pos + 1], 10))
    {
        ++pos;
        while (pos < length && base_digit(text[pos], 10))
        {
            ++pos;
        }
    }
    if (base == 10 && pos < length && (text[pos] == 'e' || text[pos] == 'E'))
    {
        size_t exponent = pos + 1;
        if (exponent < length && (text[exponent] == '+' || text[exponent] == '-'))
        {
            ++exponent;
        }
        if (exponent < length && base_digit(text[exponent], 10))
        {
            pos = exponent + 1;
            while (pos < length && base_digit(text[pos], 10))
            {
                ++pos;
            }
        }
    }
    return pos;
}

/**
 * @brief Finds the end of the area, taking into account nesting and shielding.
 * @param item REGION rule checked with duplicate strings, not NULL.
 * @param text A snapshot of strict UTF-8 with zero, not NULL.
 * @param length Length of photo without zero.
 * @param pos Position immediately after the opening separator.
 * @return End of area or line/end of snapshot for unfinished area.
 */
static size_t region_end(const owned_rule *item, const char *text, size_t length, size_t pos)
{
    const tkui_code_syntax_rule *rule = &item->rule;
    size_t depth = 1;
    while (pos < length)
    {
        if (!(rule->flags & TKUI_CODE_SYNTAX_MULTILINE) && (text[pos] == '\r' || text[pos] == '\n'))
        {
            break;
        }
        if (rule->escape && text[pos] == rule->escape)
        {
            ++pos;
            if (pos < length)
            {
                uint32_t scalar;
                size_t bytes;
                /* Without MULTILINE the shielding can also not cross CR/LF. */
                if (!(rule->flags & TKUI_CODE_SYNTAX_MULTILINE) &&
                    (text[pos] == '\r' || text[pos] == '\n'))
                {
                    break;
                }
                bytes = tkui_utf8_decode_scalar(
                    (const unsigned char *)text + pos, length - pos, &scalar);
                pos += bytes;
            }
        }
        else if (matches(text, length, pos, rule->end, item->end_size, rule->flags))
        {
            pos += item->end_size;
            if (!--depth)
            {
                return pos;
            }
        }
        else if ((rule->flags & TKUI_CODE_SYNTAX_NESTED) &&
                 matches(text, length, pos, rule->start, item->start_size, rule->flags))
        {
            ++depth;
            pos += item->start_size;
        }
        else
        {
            ++pos;
        }
    }
    return pos;
}

/**
 * @brief Checks the beginning of an explicitly specified separator between identifiers.
 * @param set An invariant scheme, not NULL.
 * @param text A strict UTF-8 snapshot, not NULL.
 * @param length Length of the image in bytes.
 * @param pos Position from zero to length.
 * @return 1 if SYMBOL, LINE or REGION match, otherwise 0.
 */
static int delimiter_at(const rule_set *set, const char *text, size_t length, size_t pos)
{
    size_t i;
    for (i = 0; i < set->count; ++i)
    {
        const owned_rule *item = &set->items[i];
        const tkui_code_syntax_rule *rule = &item->rule;
        if (rule->match != TKUI_CODE_SYNTAX_WORD && rule->match != TKUI_CODE_SYNTAX_NUMBER &&
            matches(text, length, pos, rule->start, item->start_size, rule->flags))
        {
            return 1;
        }
    }
    return 0;
}

/* The callback contract is described in tkui_code_syntax_rules.h. */
int tkui_code_rules_parse(void *context,
                          const char *text,
                          size_t length,
                          const tkui_code_parse_edit *edit,
                          tkui_code_emit_fn emit,
                          void *sink)
{
    const rule_set *set = (const rule_set *)context;
    size_t pos = 0;
    int previous_word = 0;
    (void)edit;
    while (pos < length)
    {
        size_t i, end = pos;
        int next_word = 0;
        tkui_code_token_kind token = TKUI_CODE_TOKEN_PLAIN;
        for (i = 0; i < set->count; ++i)
        {
            const owned_rule *item = &set->items[i];
            const tkui_code_syntax_rule *rule = &item->rule;
            if (rule->match == TKUI_CODE_SYNTAX_NUMBER)
            {
                end = number_end(text, length, pos);
                if (end == pos)
                {
                    continue;
                }
            }
            else
            {
                if (!matches(text, length, pos, rule->start, item->start_size, rule->flags))
                {
                    continue;
                }
                end = pos + item->start_size;
                if (rule->match == TKUI_CODE_SYNTAX_WORD &&
                    (previous_word || (end < length && word_byte((unsigned char)text[end]) &&
                                       !delimiter_at(set, text, length, end))))
                {
                    end = pos;
                    continue;
                }
                if (rule->match == TKUI_CODE_SYNTAX_LINE)
                {
                    while (end < length && text[end] != '\r' && text[end] != '\n')
                    {
                        ++end;
                    }
                }
                else if (rule->match == TKUI_CODE_SYNTAX_REGION)
                {
                    end = region_end(item, text, length, end);
                }
            }
            token = rule->token;
            next_word =
                rule->match == TKUI_CODE_SYNTAX_WORD || rule->match == TKUI_CODE_SYNTAX_NUMBER;
            break;
        }
        if (end == pos)
        {
            /* WORD is not searched within the identifier, but explicit delimiters may interrupt it. */
            end = pos + 1;
            if (word_byte((unsigned char)text[pos]))
            {
                next_word = 1;
                while (end < length && word_byte((unsigned char)text[end]))
                {
                    if (delimiter_at(set, text, length, end))
                    {
                        break;
                    }
                    ++end;
                }
            }
        }
        if (token != TKUI_CODE_TOKEN_PLAIN)
        {
            tkui_code_span span = { pos, end, token };
            if (!emit(sink, span))
            {
                return 0;
            }
        }
        pos = end;
        previous_word = next_word;
    }
    return 1;
}
