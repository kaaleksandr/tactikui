/** @file tkui_grapheme.c @brief Common UTF-8 and Unicode 17.0 graphem/word boundaries. */
#include "tkui_grapheme.h"
#include "tkui_word.h"
#include "tkui_unicode_internal.h"
#include "tactik/tkui_unicode.h"

/** @brief Compressed properties: GCB bits 0..3, InCB bits 4..5, EP bit 6, Default_Ignorable bit 7. */
typedef struct grapheme_range
{
    uint32_t first, last;
    unsigned properties;
} grapheme_range;

#include "tkui_grapheme_data_internal.h"
#include "tkui_word_data_internal.h"

/** @brief The numbers correspond to the generator tools/generate-grapheme.py. */
enum grapheme_break
{
    G_OTHER,
    G_CR,
    G_LF,
    G_CONTROL,
    G_EXTEND,
    G_ZWJ,
    G_RI,
    G_PREPEND,
    G_SPACING,
    G_L,
    G_V,
    G_T,
    G_LV,
    G_LVT
};

/** @brief Persistent context memory GB9c, GB11 and GB12/13. */
typedef struct grapheme_state
{
    unsigned previous, regional_odd, pictographic, conjunct;
} grapheme_state;

/**
 * @brief Finds the properties of a code point, calculating Hangul syllables without a table.
 * @param codepoint The valid Unicode scalar value.
 * @return Packed GCB/InCB/Extended_Pictographic; 0 for normal point.
 */
static unsigned grapheme_properties(uint32_t codepoint)
{
    size_t first = 0, end = sizeof(grapheme_ranges) / sizeof(grapheme_ranges[0]);
    if (codepoint >= 0xac00 && codepoint <= 0xd7a3)
    {
        return (codepoint - 0xac00) % 28 ? G_LVT : G_LV;
    }
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        const grapheme_range *range = &grapheme_ranges[middle];
        if (codepoint < range->first)
        {
            end = middle;
        }
        else if (codepoint > range->last)
        {
            first = middle + 1;
        }
        else
        {
            return range->properties;
        }
    }
    return 0;
}

/**
 * @brief Reads the exact Unicode property for font selection, without mixing it with the Format category.
 * @param codepoint Unicode scalar; invalid values return 0.
 * @return 1 for Default_Ignorable_Code_Point Unicode 17.0, otherwise 0.
 */
int tkui_unicode_is_default_ignorable(uint32_t codepoint)
{
    if (codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff))
    {
        return 0;
    }
    return (grapheme_properties(codepoint) & 128) != 0;
}

/**
 * @brief Checks synchronizing scalars for incremental segmentation.
 * @param codepoint A valid Unicode scalar value.
 * @return 1 if after grapheme_step the previous context state is completely displaced.
 */
int tkui_grapheme_resets_context(uint32_t codepoint)
{
    unsigned properties = grapheme_properties(codepoint);
    unsigned gcb = properties & 15;
    unsigned conjunct = (properties >> 4) & 3;
    /* RI stores parity, Extend/ZWJ can continue emoji, InCB Extend/Linker is a conjunction. */
    return gcb != G_RI && ((properties & 64) || (gcb != G_EXTEND && gcb != G_ZWJ)) &&
           conjunct != 2 && conjunct != 3;
}

/**
 * @brief Decodes one point of strict UTF-8, including the built-in U+0000.
 * @param text Borrowing available bytes; not NULL.
 * @param length The number of bytes, not less than 1.
 * @param codepoint Mandatory output; not changed on error.
 * @return The number of bytes read, or 0 if UTF-8 is incorrect or broken.
 */
static size_t grapheme_decode(const unsigned char *text, size_t length, uint32_t *codepoint)
{
    uint32_t value = text[0], minimum = 0;
    size_t count = 1, index;
    if (value >= 0xc2 && value <= 0xdf)
    {
        count = 2;
        minimum = 0x80;
        value &= 0x1f;
    }
    else if (value >= 0xe0 && value <= 0xef)
    {
        count = 3;
        minimum = 0x800;
        value &= 0x0f;
    }
    else if (value >= 0xf0 && value <= 0xf4)
    {
        count = 4;
        minimum = 0x10000;
        value &= 7;
    }
    else if (value >= 0x80)
    {
        return 0;
    }
    if (count > length)
    {
        return 0;
    }
    for (index = 1; index < count; ++index)
    {
        if ((text[index] & 0xc0) != 0x80)
        {
            return 0;
        }
        value = (value << 6) | (text[index] & 0x3f);
    }
    if (value < minimum || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff))
    {
        return 0;
    }
    *codepoint = value;
    return count;
}

/**
 * @brief Opens the common decoder to other internal Unicode modules without duplicating UTF-8 rules.
 * @param text Borrowing length bytes; NULL is allowed only if length=0.
 * @param length The number of available bytes.
 * @param codepoint Mandatory exit, saved in case of error.
 * @return 1..4 read bytes or 0 if empty/invalid range and incorrect UTF-8.
 */
size_t tkui_utf8_decode_scalar(const unsigned char *text, size_t length, uint32_t *codepoint)
{
    if (!text || !length || !codepoint)
    {
        return 0;
    }
    return grapheme_decode(text, length, codepoint);
}

/**
 * @brief Apply GB3..GB999 rules to the current point and refresh the stream context.
 * @param state The changing state of the previous points; not NULL.
 * @param properties Packaged properties of the current point.
 * @return 1 at the boundary before the current point, otherwise 0; start handles the calling code.
 */
static int grapheme_step(grapheme_state *state, unsigned properties)
{
    unsigned current = properties & 15, previous = state->previous;
    unsigned conjunct = (properties >> 4) & 3;
    int boundary = 1;
    if (previous == G_CR && current == G_LF)
    {
        boundary = 0;
    }
    else if (previous == G_CR || previous == G_LF || previous == G_CONTROL || current == G_CR ||
             current == G_LF || current == G_CONTROL)
    {
        boundary = 1;
    }
    else if ((previous == G_L &&
              (current == G_L || current == G_V || current == G_LV || current == G_LVT)) ||
             ((previous == G_LV || previous == G_V) && (current == G_V || current == G_T)) ||
             ((previous == G_LVT || previous == G_T) && current == G_T) || current == G_EXTEND ||
             current == G_ZWJ || current == G_SPACING || previous == G_PREPEND ||
             (state->conjunct == 2 && conjunct == 1) ||
             (state->pictographic == 2 && (properties & 64)) ||
             (previous == G_RI && current == G_RI && state->regional_odd))
    {
        boundary = 0;
    }
    state->regional_odd = current == G_RI ? !state->regional_odd : 0;
    if (properties & 64)
    {
        state->pictographic = 1;
    }
    else if (current == G_ZWJ && state->pictographic == 1)
    {
        state->pictographic = 2;
    }
    else if (current != G_EXTEND || state->pictographic != 1)
    {
        state->pictographic = 0;
    }
    if (conjunct == 1)
    {
        state->conjunct = 1;
    }
    else if (conjunct == 3 && state->conjunct)
    {
        state->conjunct = 2;
    }
    else if (conjunct != 2)
    {
        state->conjunct = 0;
    }
    state->previous = current;
    return boundary;
}

/**
 * @brief Reads or writes the card in one linear pass.
 * @param text Borrowing range UTF-8; NULL is allowed for empty range.
 * @param length The number of available bytes.
 * @param buffer Output pre-sufficient capacity or NULL for counting.
 * @return The number of borders is either 0 if the UTF-8 is incorrect or the map size is not possible.
 */
static size_t grapheme_scan(const char *text, size_t length, size_t *buffer)
{
    grapheme_state state = { 0 };
    size_t offset = 0, count = 1;
    if (buffer)
    {
        buffer[0] = 0;
    }
    while (offset < length)
    {
        uint32_t codepoint;
        size_t consumed =
            grapheme_decode((const unsigned char *)text + offset, length - offset, &codepoint);
        int boundary;
        if (!consumed)
        {
            return 0;
        }
        boundary = grapheme_step(&state, grapheme_properties(codepoint));
        if (offset && boundary)
        {
            if (buffer)
            {
                buffer[count] = offset;
            }
            ++count;
        }
        offset += consumed;
        if (count >= SIZE_MAX / sizeof(size_t))
        {
            return 0;
        }
    }
    if (length)
    {
        if (buffer)
        {
            buffer[count] = length;
        }
        ++count;
    }
    return count;
}

/**
 * @brief Checks the input entirely before writing the boundary map to the graph.
 * @param text Borrowing length bytes UTF-8; NULL allowed with length == 0.
 * @param length The length of the range, including the allowed U+0000; SIZE_MAX is forbidden.
 * @param buffer Output without intersection with input or NULL for size request.
 * @param capacity Output capacity in size_t; if it is not enough, the output is saved.
 * @return The number of borders with start and end, or 0 for incorrect entry/overflow.
 */
size_t tkui_grapheme_boundaries(const char *text, size_t length, size_t *buffer, size_t capacity)
{
    size_t count;
    if ((!text && length) || length == SIZE_MAX)
    {
        return 0;
    }
    count = grapheme_scan(text, length, NULL);
    if (count && buffer && capacity >= count)
    {
        grapheme_scan(text, length, buffer);
    }
    return count;
}

/**
 * @brief Finds the next boundary without re-scanning the string.
 * @param boundaries Borrowed unmodified map boundaries; not NULL.
 * @param count Number of borders, not less than 1.
 * @param offset Byte position within the map range.
 * @return Next limit, end-to-end, SIZE_MAX with incorrect arguments.
 */
size_t tkui_grapheme_next(const size_t *boundaries, size_t count, size_t offset)
{
    size_t first = 0, end = count;
    if (!boundaries || !count || boundaries[0] || offset > boundaries[count - 1])
    {
        return SIZE_MAX;
    }
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (boundaries[middle] <= offset)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    return boundaries[first < count ? first : count - 1];
}

/**
 * @brief Finds the previous boundary without re-scanning the string.
 * @param boundaries Borrowed unmodified map boundaries; not NULL.
 * @param count Number of borders, not less than 1.
 * @param offset Byte position within the map range.
 * @return Previous limit, 0 at the beginning, SIZE_MAX with invalid arguments.
 */
size_t tkui_grapheme_previous(const size_t *boundaries, size_t count, size_t offset)
{
    size_t first = 0, end = count;
    if (!boundaries || !count || boundaries[0] || offset > boundaries[count - 1])
    {
        return SIZE_MAX;
    }
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (boundaries[middle] < offset)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    return boundaries[first ? first - 1 : 0];
}

/** @brief The values correspond to the Word_Break generator; EP uses a common grapheme table. */
enum word_break
{
    W_OTHER,
    W_CR,
    W_LF,
    W_NEWLINE,
    W_EXTEND,
    W_FORMAT,
    W_ZWJ,
    W_SPACE,
    W_LETTER,
    W_HEBREW,
    W_SINGLE,
    W_DOUBLE,
    W_MID_BOTH,
    W_MID_LETTER,
    W_MID_NUM,
    W_NUMERIC,
    W_KATAKANA,
    W_EXTEND_NUM,
    W_RI
};

/** @brief The context of the meaningful properties of WB4 and the immediately preceding character WB3. */
typedef struct word_state
{
    unsigned raw, previous, before;
    int regional_odd;
} word_state;

/**
 * @brief Reads Word_Break by binary searching the secured table.
 * @param codepoint The valid Unicode scalar.
 * @return The value of word_break, OTHER if no explicit property.
 */
static unsigned word_property(uint32_t codepoint)
{
    size_t first = 0, end = sizeof(word_ranges) / sizeof(word_ranges[0]);
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        const grapheme_range *range = &word_ranges[middle];
        if (codepoint < range->first)
        {
            end = middle;
        }
        else if (codepoint > range->last)
        {
            first = middle + 1;
        }
        else
        {
            return range->properties;
        }
    }
    return W_OTHER;
}

/**
 * @brief Checks the WB4 properties excluded from the meaningful context.
 * @param property The word_break value.
 * @return 1 for Extend/Format/ZWJ, otherwise 0.
 */
static int word_ignored(unsigned property)
{
    return property == W_EXTEND || property == W_FORMAT || property == W_ZWJ;
}

/**
 * @brief Combines three explicit properties of the line separator.
 * @param property The word_break value.
 * @return 1 for CR/LF/Newline, otherwise 0.
 */
static int word_newline(unsigned property)
{
    return property == W_CR || property == W_LF || property == W_NEWLINE;
}

/**
 * @brief Implements the AHLetter Unicode rule macro.
 * @param property The word_break value.
 * @return 1 for ALetter/Hebrew_Letter, otherwise 0.
 */
static int word_letter(unsigned property)
{
    return property == W_LETTER || property == W_HEBREW;
}

/**
 * @brief Finds the next significant property for three-symbol WB6/WB7b/WB12.
 * @param text Borrowing length bytes after the current scalar; NULL only if length=0.
 * @param length The number of bytes of strict or untested UTF-8 available.
 * @return The word_break; OTHER value at the end/if incorrect UTF-8, which then rejects the scan.
 */
static unsigned word_lookahead(const char *text, size_t length)
{
    size_t offset = 0;
    while (offset < length)
    {
        uint32_t codepoint;
        size_t consumed =
            grapheme_decode((const unsigned char *)text + offset, length - offset, &codepoint);
        unsigned property;
        if (!consumed)
        {
            return W_OTHER;
        }
        property = word_property(codepoint);
        if (!word_ignored(property))
        {
            return property;
        }
        offset += consumed;
    }
    return W_OTHER;
}

/**
 * @brief Apply WB3..WB999 to a meaningful context, preserving the order of exceptions.
 * @param state Previous stream context; not NULL, not changed by this call.
 * @param current The property of the current scalar.
 * @param next The next significant property for punctuation, otherwise OTHER.
 * @param pictographic 1 for the Extended_Pictographic of the current scalar.
 * @return 1 at the boundary before the current scalar, otherwise 0; start handles scan.
 */
static int word_boundary(const word_state *state, unsigned current, unsigned next, int pictographic)
{
    unsigned previous = state->previous, before = state->before;
    int current_mid_letter =
        current == W_MID_LETTER || current == W_MID_BOTH || current == W_SINGLE;
    int previous_mid_letter =
        previous == W_MID_LETTER || previous == W_MID_BOTH || previous == W_SINGLE;
    int current_mid_num = current == W_MID_NUM || current == W_MID_BOTH || current == W_SINGLE;
    int previous_mid_num = previous == W_MID_NUM || previous == W_MID_BOTH || previous == W_SINGLE;
    if (state->raw == W_CR && current == W_LF)
    {
        return 0;
    }
    if (word_newline(state->raw) || word_newline(current))
    {
        return 1;
    }
    if ((state->raw == W_ZWJ && pictographic) || (state->raw == W_SPACE && current == W_SPACE) ||
        word_ignored(current))
    {
        return 0;
    }
    if ((word_letter(previous) && word_letter(current)) ||
        (word_letter(previous) && current_mid_letter && word_letter(next)) ||
        (word_letter(before) && previous_mid_letter && word_letter(current)) ||
        (previous == W_HEBREW && current == W_SINGLE) ||
        (previous == W_HEBREW && current == W_DOUBLE && next == W_HEBREW) ||
        (before == W_HEBREW && previous == W_DOUBLE && current == W_HEBREW) ||
        (previous == W_NUMERIC && current == W_NUMERIC) ||
        (word_letter(previous) && current == W_NUMERIC) ||
        (previous == W_NUMERIC && word_letter(current)) ||
        (before == W_NUMERIC && previous_mid_num && current == W_NUMERIC) ||
        (previous == W_NUMERIC && current_mid_num && next == W_NUMERIC) ||
        (previous == W_KATAKANA && current == W_KATAKANA) ||
        ((word_letter(previous) || previous == W_NUMERIC || previous == W_KATAKANA ||
          previous == W_EXTEND_NUM) &&
         current == W_EXTEND_NUM) ||
        (previous == W_EXTEND_NUM &&
         (word_letter(current) || current == W_NUMERIC || current == W_KATAKANA)) ||
        (previous == W_RI && current == W_RI && state->regional_odd))
    {
        return 0;
    }
    return 1;
}

/** @brief The searched byte and the two closest common boundaries of the word and grapheme. */
typedef struct word_hit
{
    size_t offset, first, last;
} word_hit;

/**
 * @brief Builds a word map or finds a segment to select in one pass.
 * @param text Borrowing length bytes UTF-8; NULL is allowed only for length=0.
 * @param length The number of available bytes, not SIZE_MAX.
 * @param buffer Output of sufficient capacity or NULL for counting or searching segment.
 * @param hit The desired byte with initial boundaries [0, length] or NULL for the map to be constructed.
 * @param bits A null buffer of length / 8 + 1 bytes for word boundaries and graphs or NULL.
 * @return The number of map borders, 1 if segment search is successful or 0 if UTF-8/size error.
 */
static size_t word_scan(
    const char *text, size_t length, size_t *buffer, word_hit *hit, unsigned char *bits)
{
    word_state state = { 0 };
    grapheme_state grapheme = { 0 };
    size_t offset = 0, count = 1;
    if (buffer)
    {
        buffer[0] = 0;
    }
    while (offset < length)
    {
        uint32_t codepoint;
        size_t consumed =
            grapheme_decode((const unsigned char *)text + offset, length - offset, &codepoint);
        unsigned properties, current, next = W_OTHER;
        int selectable;
        if (!consumed)
        {
            return 0;
        }
        current = word_property(codepoint);
        if (current == W_MID_BOTH || current == W_MID_LETTER || current == W_MID_NUM ||
            current == W_SINGLE || current == W_DOUBLE)
        {
            /* Only punctuation looks forward: each ignored-part is read no more than twice. */
            next = word_lookahead(text + offset + consumed, length - offset - consumed);
        }
        properties = grapheme_properties(codepoint);
        /* For highlighting, we support the context of each grapheme, including the scalars within the word. */
        selectable = (!hit && !bits) || grapheme_step(&grapheme, properties);
        if (offset && selectable && word_boundary(&state, current, next, (properties & 64) != 0))
        {
            if (hit)
            {
                if (offset <= hit->offset)
                {
                    hit->first = offset;
                }
                else if (hit->last == length)
                {
                    hit->last = offset;
                }
            }
            else if (bits)
            {
                bits[offset / 8] |= (unsigned char)(1u << (offset % 8));
            }
            else
            {
                if (buffer)
                {
                    buffer[count] = offset;
                }
                ++count;
            }
        }
        if (!word_ignored(current))
        {
            state.regional_odd = current == W_RI ? !state.regional_odd : 0;
            state.before = state.previous;
            state.previous = current;
        }
        else if (!offset || word_newline(state.raw))
        {
            /* WB4 does not remove the initial ignored section and the section immediately after the newline. */
            state.before = W_OTHER;
            state.previous = W_OTHER;
            state.regional_odd = 0;
        }
        state.raw = current;
        offset += consumed;
        if (count >= SIZE_MAX / sizeof(size_t))
        {
            return 0;
        }
    }
    if (length && !hit)
    {
        if (buffer)
        {
            buffer[count] = length;
        }
        ++count;
    }
    return count;
}

/**
 * @brief Checks all UTF-8 before writing default word boundaries Unicode 17.0.
 * @param text Borrowing length bytes; NULL allowed at length=0, U+0000 allowed.
 * @param length The number of available bytes, not SIZE_MAX.
 * @param buffer Output without intersection with text or NULL for size request.
 * @param capacity The buffer capacity in size_t; short buffer is preserved in full.
 * @return Number of borders including start/end, for empty text 1; for error 0 without writing.
 */
size_t tkui_word_boundaries(const char *text, size_t length, size_t *buffer, size_t capacity)
{
    size_t count;
    if ((!text && length) || length == SIZE_MAX)
    {
        return 0;
    }
    count = word_scan(text, length, NULL, NULL, NULL);
    if (count && buffer && capacity >= count)
    {
        word_scan(text, length, buffer, NULL, NULL);
    }
    return count;
}

/* The buffer contract and result codes are described in tkui_word.h. */
int tkui_word_grapheme_bits(const char *text, size_t length, unsigned char *bits)
{
    if ((!text && length) || length == SIZE_MAX || !bits ||
        !word_scan(text, length, NULL, NULL, bits))
    {
        return 0;
    }
    bits[0] |= 1u;
    bits[length / 8] |= (unsigned char)(1u << (length % 8));
    return 1;
}

/**
 * @brief Finds the word segment below the specified byte, preserving the grapheme entirely.
 * @param text Borrowing bytes strictly UTF-8, NULL allowed at length=0.
 * @param length The text size in bytes, less than SIZE_MAX.
 * @param offset Position from 0 to length in bytes. At the end the last segment is selected.
 * @param first Required start output in bytes, separate from last.
 * @param last Mandatory non-inclusive end output in bytes.
 * @return 1 on success (for empty string both limits are 0), 0 on failure without writing.
 */
int tkui_word_grapheme_range(
    const char *text, size_t length, size_t offset, size_t *first, size_t *last)
{
    word_hit hit = { offset, 0, length };
    if ((!text && length) || length == SIZE_MAX || offset > length || !first || !last ||
        first == last)
    {
        return 0;
    }
    if (!word_scan(text, length, NULL, &hit, NULL))
    {
        return 0;
    }
    *first = hit.first;
    *last = hit.last;
    return 1;
}
