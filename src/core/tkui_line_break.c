/** @file tkui_line_break.c @brief Default UAX #14 rev. 55 with limited temporary memory. */
#include "tkui_line_break.h"
#include "tkui_unicode_internal.h"
#include <stdint.h>
#include <limits.h>

/** @brief LB1 packaged classes and additional Unicode properties. */
typedef struct line_break_range
{
    uint32_t first, last;
    unsigned properties;
} line_break_range;

#include "tkui_line_break_data_internal.h"

/** @brief Flags are agreed with the generator; IGNORED exists only in the time array. */
enum
{
    LINE_CLASS_MASK = 63,
    LINE_EAST_ASIAN = 64,
    LINE_INITIAL = 128,
    LINE_FINAL = 256,
    LINE_POTENTIAL_EMOJI = 512,
    LINE_DOTTED_CIRCLE = 1024,
    LINE_IGNORED = 2048,
    LINE_MAX_BYTES = 65536
};

/** @brief Index of missing previous/next significant point. */
#define LINE_NONE SIZE_MAX

/** @brief Resolved point and references of meaningful context without repeated reverse scans. */
typedef struct line_point
{
    size_t offset, previous, next, non_space;
    unsigned properties, original;
    int numeric_tail, regional_odd;
} line_point;

/**
 * @brief Finds the fixed Unicode properties by binary search.
 * @param codepoint The valid Unicode scalar.
 * @return Packaged properties with LB1, AL allowed in the absence of an explicit range.
 */
static unsigned line_properties(uint32_t codepoint)
{
    size_t low = 0, end = sizeof(line_break_ranges) / sizeof(line_break_ranges[0]);
    while (low < end)
    {
        size_t middle = low + (end - low) / 2;
        const line_break_range *range = &line_break_ranges[middle];
        if (codepoint < range->first)
        {
            end = middle;
        }
        else if (codepoint > range->last)
        {
            low = middle + 1;
        }
        else
        {
            return range->properties;
        }
    }
    return LB_AL;
}

/**
 * @brief Reads the class of the significant point or the sentinel of the start/end.
 * @param points Borrowed prepared array; not NULL.
 * @param index A valid index is either LINE_NONE.
 * @return LB or UINT_MAX class for the missing point.
 */
static unsigned line_class(const line_point *points, size_t index)
{
    return index == LINE_NONE ? UINT_MAX : points[index].properties & LINE_CLASS_MASK;
}

/**
 * @brief Checks for a required Unicode string separator.
 * @param value Allowed class LB or sentinel.
 * @return 1 for BK/CR/LF/NL, otherwise 0.
 */
static int line_hard(unsigned value)
{
    return value == LB_BK || value == LB_CR || value == LB_LF || value == LB_NL;
}

/**
 * @brief Tests the unified class of alphabetic symbols of the LB23/LB28 rules.
 * @param value Allowed class LB or sentinel.
 * @return 1 for AL/HL, otherwise 0.
 */
static int line_letter(unsigned value)
{
    return value == LB_AL || value == LB_HL;
}

/**
 * @brief Checks the Korean syllable component class.
 * @param value Allowed class LB or sentinel.
 * @return 1 for JL/JV/JT/H2/H3, otherwise 0.
 */
static int line_hangul(unsigned value)
{
    return value == LB_JL || value == LB_JV || value == LB_JT || value == LB_H2 || value == LB_H3;
}

/**
 * @brief Checks the base of the orthographic syllable LB28a.
 * @param point Borrowed significant point or NULL for sentinel.
 * @return 1 for AK/AS/DOTTED CIRCLE, otherwise 0.
 */
static int line_orthographic(const line_point *point)
{
    unsigned value;
    if (!point)
    {
        return 0;
    }
    value = point->properties & LINE_CLASS_MASK;
    return value == LB_AK || value == LB_AS || (point->properties & LINE_DOTTED_CIRCLE) != 0;
}

/**
 * @brief Resolves LB9/LB10 and caches the context of spaces, numbers, RIs, and meaningful neighbors.
 * @param text Borrowing already checked UTF-8 length byte; not NULL if count>0.
 * @param length The length of the range up to LINE_MAX_BYTES.
 * @param points Output of sufficient count element capacity; not NULL.
 * @param count The exact number of scalars text, not less than 1.
 * @return It does not return anything; it does not allocate memory or change the source text.
 */
static void line_prepare(const char *text, size_t length, line_point *points, size_t count)
{
    size_t index, offset = 0, previous = LINE_NONE, next = LINE_NONE;
    for (index = 0; index < count; ++index)
    {
        line_point *point = &points[index];
        uint32_t codepoint;
        size_t consumed = tkui_utf8_decode_scalar(
            (const unsigned char *)text + offset, length - offset, &codepoint);
        unsigned before = line_class(points, previous), value;
        point->offset = offset;
        point->previous = previous;
        point->properties = line_properties(codepoint);
        point->original = point->properties & LINE_CLASS_MASK;
        point->numeric_tail = 0;
        point->regional_odd = 0;
        if (point->original == LB_CM || point->original == LB_ZWJ)
        {
            if (previous != LINE_NONE && !line_hard(before) && before != LB_SP && before != LB_ZW)
            {
                point->properties = points[previous].properties | LINE_IGNORED;
            }
            else
            {
                /* LB10 replaces all properties of the residual CM/ZWJ with the properties of the ordinary A. */
                point->properties = LB_AL;
            }
        }
        value = point->properties & LINE_CLASS_MASK;
        point->non_space = value == LB_SP
                               ? (previous == LINE_NONE ? LINE_NONE : points[previous].non_space)
                               : index;
        if (!(point->properties & LINE_IGNORED))
        {
            point->numeric_tail =
                value == LB_NU || ((value == LB_SY || value == LB_IS) && previous != LINE_NONE &&
                                   points[previous].numeric_tail);
            point->regional_odd =
                value == LB_RI && (previous == LINE_NONE || !points[previous].regional_odd);
            previous = index;
        }
        offset += consumed;
    }
    for (index = count; index; --index)
    {
        line_point *point = &points[index - 1];
        point->next = next;
        if (!(point->properties & LINE_IGNORED))
        {
            next = index - 1;
        }
    }
}

/**
 * @brief Apply the LB2..LB31 ordered rules to a single source boundary.
 * @param points Borrowed fully prepared array; not NULL.
 * @param index The index of the current point, strictly less than the number of scalars.
 * @return NONE/ALLOWED/MANDATORY; the end of the text is published by the calling code under LB3.
 */
static tkui_line_break_kind line_opportunity(const line_point *points, size_t index)
{
    const line_point *current, *left, *before, *non_space;
    unsigned a, b, c, d, raw_left;
    size_t left_index, before_index, non_space_index;
    if (!index)
    {
        return TKUI_LINE_BREAK_NONE;
    }
    current = &points[index];
    raw_left = points[index - 1].original;
    b = current->original;
    if (raw_left == LB_BK)
    {
        return TKUI_LINE_BREAK_MANDATORY;
    }
    if (raw_left == LB_CR && b == LB_LF)
    {
        return TKUI_LINE_BREAK_NONE;
    }
    if (line_hard(raw_left))
    {
        return TKUI_LINE_BREAK_MANDATORY;
    }
    if (line_hard(b) || b == LB_SP || b == LB_ZW)
    {
        return TKUI_LINE_BREAK_NONE;
    }
    left_index = current->previous;
    left = &points[left_index];
    non_space_index = left->non_space;
    non_space = non_space_index == LINE_NONE ? NULL : &points[non_space_index];
    if (line_class(points, non_space_index) == LB_ZW)
    {
        return TKUI_LINE_BREAK_ALLOWED;
    }
    if (raw_left == LB_ZWJ || (current->properties & LINE_IGNORED))
    {
        return TKUI_LINE_BREAK_NONE;
    }
    a = left->properties & LINE_CLASS_MASK;
    b = current->properties & LINE_CLASS_MASK;
    c = line_class(points, current->next);
    d = current->next == LINE_NONE ? UINT_MAX : line_class(points, points[current->next].next);
    before_index = left->previous;
    before = before_index == LINE_NONE ? NULL : &points[before_index];
    /* LB11..LB17 have priority over the allowance of the transfer after the space LB18. */
    if (a == LB_WJ || b == LB_WJ || a == LB_GL ||
        (b == LB_GL && a != LB_SP && a != LB_BA && a != LB_HY && a != LB_HH) || b == LB_CL ||
        b == LB_CP || b == LB_EX || b == LB_SY || line_class(points, non_space_index) == LB_OP)
    {
        return TKUI_LINE_BREAK_NONE;
    }
    if (non_space && (non_space->properties & LINE_CLASS_MASK) == LB_QU &&
        (non_space->properties & LINE_INITIAL))
    {
        unsigned context = line_class(points, non_space->previous);
        if (context == UINT_MAX || line_hard(context) || context == LB_OP || context == LB_QU ||
            context == LB_GL || context == LB_SP || context == LB_ZW)
        {
            return TKUI_LINE_BREAK_NONE;
        }
    }
    if (b == LB_QU && (current->properties & LINE_FINAL) &&
        (c == UINT_MAX || line_hard(c) || c == LB_SP || c == LB_GL || c == LB_WJ || c == LB_CL ||
         c == LB_QU || c == LB_CP || c == LB_EX || c == LB_IS || c == LB_SY || c == LB_ZW))
    {
        return TKUI_LINE_BREAK_NONE;
    }
    if (a == LB_SP && b == LB_IS && c == LB_NU)
    {
        return TKUI_LINE_BREAK_ALLOWED;
    }
    if (b == LB_IS ||
        ((line_class(points, non_space_index) == LB_CL ||
          line_class(points, non_space_index) == LB_CP) &&
         b == LB_NS) ||
        (line_class(points, non_space_index) == LB_B2 && b == LB_B2))
    {
        return TKUI_LINE_BREAK_NONE;
    }
    if (a == LB_SP)
    {
        return TKUI_LINE_BREAK_ALLOWED;
    }
    /* Ambiguous quotes are allowed in Pi/Pf and EastAsian, without locale tailoring. */
    if ((b == LB_QU && !(current->properties & LINE_INITIAL)) ||
        (a == LB_QU && !(left->properties & LINE_FINAL)) ||
        (b == LB_QU && (!(left->properties & LINE_EAST_ASIAN) || c == UINT_MAX ||
                        !(points[current->next].properties & LINE_EAST_ASIAN))) ||
        (a == LB_QU && (!(current->properties & LINE_EAST_ASIAN) || !before ||
                        !(before->properties & LINE_EAST_ASIAN))))
    {
        return TKUI_LINE_BREAK_NONE;
    }
    if (a == LB_CB || b == LB_CB)
    {
        return TKUI_LINE_BREAK_ALLOWED;
    }
    if ((a == LB_HY || a == LB_HH) && line_letter(b))
    {
        unsigned context = line_class(points, before_index);
        if (context == UINT_MAX || line_hard(context) || context == LB_SP || context == LB_ZW ||
            context == LB_CB || context == LB_GL)
        {
            return TKUI_LINE_BREAK_NONE;
        }
    }
    if (b == LB_BA || b == LB_HH || b == LB_HY || b == LB_NS || a == LB_BB ||
        ((a == LB_HY || a == LB_HH) && line_class(points, before_index) == LB_HL && b != LB_HL) ||
        (a == LB_SY && b == LB_HL) || b == LB_IN)
    {
        return TKUI_LINE_BREAK_NONE;
    }
    if ((line_letter(a) && b == LB_NU) || (a == LB_NU && line_letter(b)) ||
        (a == LB_PR && (b == LB_ID || b == LB_EB || b == LB_EM)) ||
        ((a == LB_ID || a == LB_EB || a == LB_EM) && b == LB_PO) ||
        ((a == LB_PR || a == LB_PO) && line_letter(b)) ||
        (line_letter(a) && (b == LB_PR || b == LB_PO)))
    {
        return TKUI_LINE_BREAK_NONE;
    }
    /* numeric_tail caches NU (SY|IS)*: long-tail check remains linear. */
    if (((b == LB_PO || b == LB_PR) &&
         (left->numeric_tail || ((a == LB_CL || a == LB_CP) && before && before->numeric_tail))) ||
        ((a == LB_PO || a == LB_PR) && b == LB_OP && (c == LB_NU || (c == LB_IS && d == LB_NU))) ||
        ((a == LB_PO || a == LB_PR || a == LB_HY || a == LB_IS || left->numeric_tail) &&
         b == LB_NU))
    {
        return TKUI_LINE_BREAK_NONE;
    }
    if ((a == LB_JL && (b == LB_JL || b == LB_JV || b == LB_H2 || b == LB_H3)) ||
        ((a == LB_JV || a == LB_H2) && (b == LB_JV || b == LB_JT)) ||
        ((a == LB_JT || a == LB_H3) && b == LB_JT) || (line_hangul(a) && b == LB_PO) ||
        (a == LB_PR && line_hangul(b)) || (line_letter(a) && line_letter(b)))
    {
        return TKUI_LINE_BREAK_NONE;
    }
    if ((a == LB_AP && line_orthographic(current)) ||
        (line_orthographic(left) && (b == LB_VF || b == LB_VI)) ||
        (line_orthographic(before) && a == LB_VI &&
         (b == LB_AK || (current->properties & LINE_DOTTED_CIRCLE))) ||
        (line_orthographic(left) && line_orthographic(current) && c == LB_VF) ||
        (a == LB_IS && line_letter(b)) ||
        ((line_letter(a) || a == LB_NU) && b == LB_OP &&
         !(current->properties & LINE_EAST_ASIAN)) ||
        (a == LB_CP && !(left->properties & LINE_EAST_ASIAN) && (line_letter(b) || b == LB_NU)) ||
        (a == LB_RI && b == LB_RI && left->regional_odd) ||
        ((a == LB_EB || (left->properties & LINE_POTENTIAL_EMOJI)) && b == LB_EM))
    {
        return TKUI_LINE_BREAK_NONE;
    }
    return TKUI_LINE_BREAK_ALLOWED;
}

/**
 * @brief Forms an atomic list of portability after full UTF-8 and memory check.
 * @param text Borrowing length bytes; NULL allowed at length=0, U+0000 allowed.
 * @param length The length of the range up to LINE_MAX_BYTES.
 * @param buffer Output of capacity structures is either NULL; does not intersect with text/required.
 * @param capacity Output capacity; short buffer is fully preserved.
 * @param required Mandatory output of the number of possibilities; saved on error.
 * @return OK or ARGUMENT/FORMAT/MEMORY; workspace is released on any successful path.
 */
tkui_status tkui_line_breaks(
    const char *text, size_t length, tkui_line_break *buffer, size_t capacity, size_t *required)
{
    size_t offset = 0, count = 0, index, breaks = 1, written = 0;
    line_point *points = NULL;
    if ((!text && length) || !required)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (length > LINE_MAX_BYTES)
    {
        return TKUI_ERROR_FORMAT;
    }
    while (offset < length)
    {
        uint32_t codepoint;
        size_t consumed = tkui_utf8_decode_scalar(
            (const unsigned char *)text + offset, length - offset, &codepoint);
        if (!consumed)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        offset += consumed;
        ++count;
    }
    if (count)
    {
        points = (line_point *)tkui_alloc(count * sizeof(*points));
        if (!points)
        {
            return TKUI_ERROR_MEMORY;
        }
        line_prepare(text, length, points, count);
        for (index = 0; index < count; ++index)
        {
            if (line_opportunity(points, index) != TKUI_LINE_BREAK_NONE)
            {
                ++breaks;
            }
        }
    }
    if (buffer && capacity >= breaks)
    {
        for (index = 0; index < count; ++index)
        {
            tkui_line_break_kind kind = line_opportunity(points, index);
            if (kind != TKUI_LINE_BREAK_NONE)
            {
                buffer[written].byte_offset = points[index].offset;
                buffer[written].kind = kind;
                ++written;
            }
        }
        buffer[written].byte_offset = length;
        buffer[written].kind = TKUI_LINE_BREAK_MANDATORY;
    }
    tkui_free(points);
    *required = breaks;
    return TKUI_OK;
}
