/** @file tkui_text_block.c @brief Compose independent strings with explicit Unicode separators. */
#include "tkui_text_block.h"
#include "tkui_text_internal.h"
#include "../core/tkui_raster_internal.h"
#include "../core/tkui_grapheme.h"
#include "../core/tkui_line_break.h"
#include <tactik/tkui_unicode.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/** @brief One possessing string and its source/visual geometry. */
typedef struct block_line
{
    tkui_text_layout *layout;
    tkui_text_block_line info;
} block_line;

/** @brief The owner bitmap strings do not borrow the font or source text. */
struct tkui_text_block
{
    tkui_text_block_metrics metrics;
    block_line *lines;
    size_t capacity, bitmap_bytes;
    int maximum_width, unicode_wrap;
};

/** @brief Block boundaries are agreed with the single-line text engine. */
enum
{
    BLOCK_MAX_BYTES = 65536,
    BLOCK_MAX_LINES = 4096,
    BLOCK_MAX_BITMAP_BYTES = 64 * 1024 * 1024,
    BLOCK_MAX_COORDINATE = 64 * 1024 * 1024
};

/**
 * @brief Releases all rows, including the partially created block.
 * @param block The block to be passed is either NULL.
 * @return Returns nothing; independent source fonts are not changed.
 */
void tkui_text_block_destroy(tkui_text_block *block)
{
    size_t index;
    if (block)
    {
        for (index = 0; index < block->metrics.line_count; ++index)
        {
            tkui_text_layout_destroy(block->lines[index].layout);
        }
        free(block->lines);
        free(block);
    }
}

/**
 * @brief Reads the length of the explicit Unicode translation in validated UTF-8.
 * @param text Borrowing bytes without zero; available remaining bytes.
 * @param remaining The number of available bytes, may be 0.
 * @return 1/2/3 byte string translation or 0; CRLF is considered a single separator.
 */
static size_t block_break_bytes(const char *text, size_t remaining)
{
    if (!remaining)
    {
        return 0;
    }
    if (*text == '\r')
    {
        return remaining > 1 && text[1] == '\n' ? 2u : 1u;
    }
    if (*text == '\n' || *text == '\v' || *text == '\f')
    {
        return 1;
    }
    if (remaining >= 2 && (unsigned char)text[0] == 0xc2 && (unsigned char)text[1] == 0x85)
    {
        return 2;
    }
    if (remaining >= 3 && (unsigned char)text[0] == 0xe2 && (unsigned char)text[1] == 0x80 &&
        ((unsigned char)text[2] == 0xa8 || (unsigned char)text[2] == 0xa9))
    {
        return 3;
    }
    return 0;
}

/**
 * @brief Adds one row after checking the total resources and geometry.
 * @param block Changeable owner block; not NULL.
 * @param layout The ready string to pass; not NULL, accepted even on error.
 * @param first The beginning of the string contents in bytes.
 * @param last End of content, not less than first.
 * @param next End of translation line or last at the end of text.
 * @param gap An additional space before the non-first line, from 0 to 4096.
 * @return OK or MEMORY/LIMIT; layout is accepted and released also on error.
 */
static tkui_text_status block_store(tkui_text_block *block,
                                    tkui_text_layout *layout,
                                    size_t first,
                                    size_t last,
                                    size_t next,
                                    int gap)
{
    block_line line;
    size_t bytes;
    int64_t bottom;
    memset(&line, 0, sizeof(line));
    if (block->metrics.line_count == BLOCK_MAX_LINES)
    {
        tkui_text_layout_destroy(layout);
        return TKUI_TEXT_LIMIT;
    }
    line.layout = layout;
    tkui_text_layout_metrics(line.layout, &line.info.metrics);
    line.info.content_width = line.info.metrics.width;
    line.info.first = first;
    line.info.last = last;
    line.info.next = next;
    line.info.top = block->metrics.height + (block->metrics.line_count ? gap : 0);
    bytes = tkui_text_layout_bitmap_bytes(line.layout);
    bottom = (int64_t)line.info.top + line.info.metrics.height;
    if (bytes > BLOCK_MAX_BITMAP_BYTES - block->bitmap_bytes || bottom > BLOCK_MAX_COORDINATE ||
        line.info.metrics.width > BLOCK_MAX_COORDINATE)
    {
        tkui_text_layout_destroy(line.layout);
        return TKUI_TEXT_LIMIT;
    }
    if (block->metrics.line_count == block->capacity)
    {
        size_t capacity = block->capacity ? block->capacity * 2 : 16;
        block_line *lines = (block_line *)realloc(block->lines, capacity * sizeof(*lines));
        if (!lines)
        {
            tkui_text_layout_destroy(line.layout);
            return TKUI_TEXT_MEMORY;
        }
        block->lines = lines;
        block->capacity = capacity;
    }
    block->lines[block->metrics.line_count++] = line;
    block->metrics.height = (int)bottom;
    if (line.info.metrics.width > block->metrics.width)
    {
        block->metrics.width = line.info.metrics.width;
    }
    block->bitmap_bytes += bytes;
    return TKUI_TEXT_OK;
}

/**
 * @brief Picks the inserting prefix from a single grapheme by exponential/binary search.
 * @param font Borrowed font before return; not NULL.
 * @param paragraph Borrowed bidi-image; not NULL.
 * @param boundaries Borrowing map by paragraph graph; count of elements.
 * @param count Number of borders, not less than 2.
 * @param first Start index, less than count-1.
 * @param width The allowed width in physical pixels, is non-negative.
 * @param finish Required end index output, more than first.
 * @param result Mandatory owner output of the selected string; NULL on error.
 * @return OK or layout error; the first grapheme that is too wide is still preserved in its entirety.
 */
static tkui_text_status block_fit(tkui_text_font *font,
                                  const tkui_text_paragraph *paragraph,
                                  const size_t *boundaries,
                                  size_t count,
                                  size_t first,
                                  int width,
                                  size_t *finish,
                                  tkui_text_layout **result)
{
    size_t low = first + 1, high = count - 1, candidate_end = low;
    tkui_text_layout *best = NULL;
    tkui_text_metrics metrics;
    tkui_text_status status =
        tkui_text_paragraph_layout(font, paragraph, boundaries[first], boundaries[low], &best);
    *result = NULL;
    if (status != TKUI_TEXT_OK)
    {
        return status;
    }
    tkui_text_layout_metrics(best, &metrics);
    if (metrics.width <= width)
    {
        while (candidate_end < count - 1)
        {
            tkui_text_layout *candidate = NULL;
            size_t length = candidate_end - first;
            candidate_end = length > (count - 1 - first) / 2 ? count - 1 : first + length * 2;
            status = tkui_text_paragraph_layout(
                font, paragraph, boundaries[first], boundaries[candidate_end], &candidate);
            if (status != TKUI_TEXT_OK)
            {
                tkui_text_layout_destroy(best);
                return status;
            }
            tkui_text_layout_metrics(candidate, &metrics);
            if (metrics.width > width)
            {
                tkui_text_layout_destroy(candidate);
                high = candidate_end;
                break;
            }
            tkui_text_layout_destroy(best);
            best = candidate;
            low = candidate_end;
        }
        while (high > low + 1)
        {
            tkui_text_layout *candidate = NULL;
            size_t middle = low + (high - low) / 2;
            status = tkui_text_paragraph_layout(
                font, paragraph, boundaries[first], boundaries[middle], &candidate);
            if (status != TKUI_TEXT_OK)
            {
                tkui_text_layout_destroy(best);
                return status;
            }
            tkui_text_layout_metrics(candidate, &metrics);
            if (metrics.width <= width)
            {
                tkui_text_layout_destroy(best);
                best = candidate;
                low = middle;
            }
            else
            {
                tkui_text_layout_destroy(candidate);
                high = middle;
            }
        }
    }
    *finish = low;
    *result = best;
    return TKUI_TEXT_OK;
}

/**
 * @brief Prepares the nearest previous preferred graphem boundary of UAX #14.
 * @param text Borrowed UTF-8 single paragraph length byte; not NULL, already checked.
 * @param length The number of bytes before BLOCK_MAX_BYTES.
 * @param boundaries Borrowed graphem map count elements; not NULL.
 * @param count Number of map elements, not less than 2.
 * @param result Mandatory possessing output count indexes, released free; NULL on error.
 * @return OK or MEMORY/FORMAT; index 0 means no previously suitable break.
 */
static tkui_text_status block_preferred(
    const char *text, size_t length, const size_t *boundaries, size_t count, size_t **result)
{
    tkui_line_break *opportunities = NULL;
    size_t *preferred = NULL;
    size_t required, index, grapheme = 0;
    tkui_status status;
    *result = NULL;
    status = tkui_line_breaks(text, length, NULL, 0, &required);
    if (status != TKUI_OK)
    {
        return status == TKUI_ERROR_MEMORY ? TKUI_TEXT_MEMORY : TKUI_TEXT_FORMAT;
    }
    opportunities = (tkui_line_break *)malloc(required * sizeof(*opportunities));
    preferred = (size_t *)calloc(count, sizeof(*preferred));
    if (!opportunities || !preferred)
    {
        free(opportunities);
        free(preferred);
        return TKUI_TEXT_MEMORY;
    }
    status = tkui_line_breaks(text, length, opportunities, required, &required);
    if (status != TKUI_OK)
    {
        free(opportunities);
        free(preferred);
        return status == TKUI_ERROR_MEMORY ? TKUI_TEXT_MEMORY : TKUI_TEXT_FORMAT;
    }
    for (index = 0; index < required; ++index)
    {
        size_t offset = opportunities[index].byte_offset;
        while (grapheme + 1 < count && boundaries[grapheme] < offset)
        {
            ++grapheme;
        }
        if (boundaries[grapheme] == offset)
        {
            preferred[grapheme] = grapheme;
        }
    }
    for (index = 1; index < count; ++index)
    {
        if (!preferred[index])
        {
            preferred[index] = preferred[index - 1];
        }
    }
    free(opportunities);
    *result = preferred;
    return TKUI_TEXT_OK;
}

/**
 * @brief Specifies the graphem fit with the preferred Unicode break and the final ASCII spaces.
 * @param font Borrowed font before return; not NULL.
 * @param paragraph Borrowing snapshot of the source paragraph; not NULL.
 * @param text Borrowing UTF-8 of the same paragraph; not NULL.
 * @param boundaries Borrowed graphem map count elements; not NULL.
 * @param preferred Borrowing map of previous breaks of count elements; not NULL.
 * @param count The number of graphem boundaries, not less than 2.
 * @param width The permissible physical width without finite individual SPs.
 * @param start The index of the beginning of the string, strictly less than *finish.
 * @param finish The variable index of the last boundary obtained by a successful block_fit.
 * @param layout Changeable owner layout block_fit; replaced on specifying, NULL on error.
 * @return OK or shaping/resolver error; failure releases the passed layout.
 */
static tkui_text_status block_unicode_fit(tkui_text_font *font,
                                          const tkui_text_paragraph *paragraph,
                                          const char *text,
                                          const size_t *boundaries,
                                          const size_t *preferred,
                                          size_t count,
                                          int width,
                                          size_t start,
                                          size_t *finish,
                                          tkui_text_layout **layout)
{
    size_t extended = *finish, chosen;
    tkui_text_layout *replacement = NULL;
    tkui_text_status status;
    if (extended + 1 == count)
    {
        return TKUI_TEXT_OK;
    }
    while (extended + 1 < count && text[boundaries[extended]] == ' ' &&
           boundaries[extended + 1] == boundaries[extended] + 1)
    {
        /* Only a separate SP: combining on the space can have a visible pattern. */
        ++extended;
    }
    chosen = preferred[extended];
    if (chosen <= start)
    {
        chosen = extended;
    }
    {
        size_t probe = extended + 1;
        while (probe < count && preferred[probe] != probe)
        {
            ++probe;
        }
        if (probe < count)
        {
            size_t trim = probe;
            tkui_text_layout *candidate = NULL;
            tkui_text_metrics metrics;
            while (trim > start && boundaries[trim] == boundaries[trim - 1] + 1 &&
                   text[boundaries[trim - 1]] == ' ')
            {
                --trim;
            }
            /* The ligature of the whole word can be already the first prefix f/ff. */
            status = tkui_text_paragraph_layout(
                font, paragraph, boundaries[start], boundaries[trim], &candidate);
            if (status != TKUI_TEXT_OK)
            {
                tkui_text_layout_destroy(*layout);
                *layout = NULL;
                return status;
            }
            tkui_text_layout_metrics(candidate, &metrics);
            if (metrics.width <= width)
            {
                chosen = probe;
            }
            tkui_text_layout_destroy(candidate);
        }
    }
    if (chosen == *finish)
    {
        return TKUI_TEXT_OK;
    }
    status = tkui_text_paragraph_layout(
        font, paragraph, boundaries[start], boundaries[chosen], &replacement);
    tkui_text_layout_destroy(*layout);
    *layout = replacement;
    if (status == TKUI_TEXT_OK)
    {
        *finish = chosen;
    }
    return status;
}

/**
 * @brief Define a frame alignment without finite individual SPs, while preserving the complete geometry.
 * @param font Borrowed font before return; not NULL.
 * @param paragraph Borrowing snapshot of the source paragraph; not NULL.
 * @param text The borrowed source bytes of the paragraph; not NULL.
 * @param boundaries Borrowed graphem map containing start..finish; not NULL.
 * @param start The index of the beginning of the finished line, strictly less than finish.
 * @param finish End of finished line index.
 * @param layout Borrowed full layout with ending spaces; not NULL.
 * @param content_left The mandatory output starts the frame relative to the full layout.
 * @param content_width Mandatory output of frame width; both outputs are saved on error.
 * @return OK or shaping/resolver error; the temporary truncated string is always released.
 */
static tkui_text_status block_content_frame(tkui_text_font *font,
                                            const tkui_text_paragraph *paragraph,
                                            const char *text,
                                            const size_t *boundaries,
                                            size_t start,
                                            size_t finish,
                                            const tkui_text_layout *layout,
                                            int *content_left,
                                            int *content_width)
{
    tkui_text_layout *trimmed = NULL;
    tkui_text_metrics metrics, full_metrics;
    tkui_text_caret beginning = { 0, TKUI_TEXT_DOWNSTREAM };
    size_t trim = finish;
    tkui_text_status status;
    int full_x, trimmed_x;
    while (trim > start && boundaries[trim] == boundaries[trim - 1] + 1 &&
           text[boundaries[trim - 1]] == ' ')
    {
        --trim;
    }
    if (trim == finish)
    {
        tkui_text_layout_metrics(layout, &metrics);
        *content_left = 0;
        *content_width = metrics.width;
        return TKUI_TEXT_OK;
    }
    status =
        tkui_text_paragraph_layout(font, paragraph, boundaries[start], boundaries[trim], &trimmed);
    if (status == TKUI_TEXT_OK)
    {
        tkui_text_layout_metrics(trimmed, &metrics);
        tkui_text_layout_metrics(layout, &full_metrics);
        if (metrics.ink_width > 0 && full_metrics.ink_width > 0)
        {
            /* Bitmap is bound to whole pixels, and rounded cart at SP=10.5 px gives +1. */
            full_x = full_metrics.ink_x;
            trimmed_x = metrics.ink_x;
        }
        else
        {
            status = tkui_text_grapheme_geometry(layout, &beginning, &full_x);
            if (status == TKUI_TEXT_OK)
            {
                status = tkui_text_grapheme_geometry(trimmed, &beginning, &trimmed_x);
            }
        }
    }
    if (status == TKUI_TEXT_OK)
    {
        /* In RTL, the final logical SPs are on the left; source offsets are preserved. */
        *content_left = full_x - trimmed_x;
        *content_width = metrics.width;
    }
    tkui_text_layout_destroy(trimmed);
    return status;
}

/**
 * @brief Adds an explicit line or paragraph with graphem/preferred Unicode soft wrap.
 * @param block A modifiable block with a maximum_width policy; not NULL.
 * @param font Borrowed font before return; not NULL.
 * @param text Local UTF-8 copy modifiable; not NULL.
 * @param first The beginning of the paragraph in source bytes.
 * @param last End of content, not less than first.
 * @param next End of hard break or last at the end of the text.
 * @param direction AUTO/LTR/RTL of a whole paragraph.
 * @param gap Line spacing from 0 to 4096 physical pixels.
 * @return OK or text/memory/limit error; temporary snapshot/card is always cleared.
 */
static tkui_text_status block_append(tkui_text_block *block,
                                     tkui_text_font *font,
                                     char *text,
                                     size_t first,
                                     size_t last,
                                     size_t next,
                                     tkui_text_direction direction,
                                     int gap)
{
    tkui_text_status status;
    tkui_text_layout *layout = NULL;
    tkui_text_paragraph *paragraph = NULL;
    size_t count, start = 0, *boundaries = NULL, *preferred = NULL;
    char saved = text[last];
    text[last] = 0;
    if (block->maximum_width < 0 || first == last)
    {
        status = tkui_text_layout_create(font, text + first, direction, &layout);
        text[last] = saved;
        return status == TKUI_TEXT_OK ? block_store(block, layout, first, last, next, gap) : status;
    }
    status = tkui_text_paragraph_create(text + first, direction, &paragraph);
    count = tkui_grapheme_boundaries(text + first, last - first, NULL, 0);
    if (status == TKUI_TEXT_OK)
    {
        boundaries = (size_t *)malloc(count * sizeof(*boundaries));
        if (!boundaries)
        {
            status = TKUI_TEXT_MEMORY;
        }
        else
        {
            tkui_grapheme_boundaries(text + first, last - first, boundaries, count);
            if (block->unicode_wrap)
            {
                status = block_preferred(text + first, last - first, boundaries, count, &preferred);
            }
        }
    }
    text[last] = saved;
    while (status == TKUI_TEXT_OK && start + 1 < count)
    {
        size_t finish;
        int content_left = 0, content_width = 0;
        if (block->metrics.line_count == BLOCK_MAX_LINES)
        {
            status = TKUI_TEXT_LIMIT;
            break;
        }
        status = block_fit(
            font, paragraph, boundaries, count, start, block->maximum_width, &finish, &layout);
        if (status == TKUI_TEXT_OK && preferred)
        {
            status = block_unicode_fit(font,
                                       paragraph,
                                       text + first,
                                       boundaries,
                                       preferred,
                                       count,
                                       block->maximum_width,
                                       start,
                                       &finish,
                                       &layout);
            if (status == TKUI_TEXT_OK)
            {
                status = block_content_frame(font,
                                             paragraph,
                                             text + first,
                                             boundaries,
                                             start,
                                             finish,
                                             layout,
                                             &content_left,
                                             &content_width);
                if (status != TKUI_TEXT_OK)
                {
                    tkui_text_layout_destroy(layout);
                    layout = NULL;
                }
            }
        }
        if (status == TKUI_TEXT_OK)
        {
            status = block_store(block,
                                 layout,
                                 first + boundaries[start],
                                 first + boundaries[finish],
                                 finish + 1 == count ? next : first + boundaries[finish],
                                 gap);
            if (status == TKUI_TEXT_OK && preferred)
            {
                tkui_text_block_line *line = &block->lines[block->metrics.line_count - 1].info;
                line->content_left = content_left;
                line->content_width = content_width;
                line->left = -content_left;
            }
            start = finish;
        }
    }
    free(boundaries);
    free(preferred);
    tkui_text_paragraph_destroy(paragraph);
    return status;
}

/**
 * @brief Splits the tested UTF-8 and forms independent strings with a common budget.
 * @param font Borrowed font before return; not NULL.
 * @param text Borrowed UTF-8 with zero up to 65536 bytes; not NULL.
 * @param direction AUTO/LTR/RTL for each individual line.
 * @param line_gap Additional space from 0 to 4096 physical pixels.
 * @param maximum_width -1 disables soft wrap; otherwise the width is allowed from 0 to 64 million pixels.
 * @param unicode_wrap 0 for graphem fit, 1 for preferred UAX #14 boundaries.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or ARGUMENT/FORMAT/MEMORY/LIMIT/error resolver; the temporary copy is always cleared.
 */
static tkui_text_status block_create(tkui_text_font *font,
                                     const char *text,
                                     tkui_text_direction direction,
                                     int line_gap,
                                     int maximum_width,
                                     int unicode_wrap,
                                     tkui_text_block **result)
{
    tkui_text_block *block;
    char *copy;
    size_t bytes, first = 0, index = 0;
    tkui_text_status status = TKUI_TEXT_OK;
    if (!result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = NULL;
    if (!font || !tkui_utf8_validate(text) || direction < TKUI_TEXT_AUTO ||
        direction > TKUI_TEXT_RTL || line_gap < 0 || line_gap > 4096 || maximum_width < -1 ||
        maximum_width > BLOCK_MAX_COORDINATE)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    bytes = strlen(text);
    if (bytes > BLOCK_MAX_BYTES)
    {
        return TKUI_TEXT_LIMIT;
    }
    block = (tkui_text_block *)calloc(1, sizeof(*block));
    copy = (char *)malloc(bytes + 1);
    if (!block || !copy)
    {
        free(block);
        free(copy);
        return TKUI_TEXT_MEMORY;
    }
    memcpy(copy, text, bytes + 1);
    block->metrics.byte_length = bytes;
    block->maximum_width = maximum_width;
    block->unicode_wrap = unicode_wrap;
    while (index < bytes && status == TKUI_TEXT_OK)
    {
        size_t length = block_break_bytes(copy + index, bytes - index);
        if (length)
        {
            status =
                block_append(block, font, copy, first, index, index + length, direction, line_gap);
            index += length;
            first = index;
        }
        else
        {
            ++index;
        }
    }
    if (status == TKUI_TEXT_OK)
    {
        status = block_append(block, font, copy, first, bytes, bytes, direction, line_gap);
    }
    free(copy);
    if (status != TKUI_TEXT_OK)
    {
        tkui_text_block_destroy(block);
        return status;
    }
    *result = block;
    if (maximum_width >= 0 && block->metrics.width > maximum_width)
    {
        block->metrics.width = maximum_width;
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Forms the block only by explicit Unicode translations of strings.
 * @param font Borrowed font before return; not NULL.
 * @param text Borrowed UTF-8 with zero up to 65536 bytes; not NULL.
 * @param direction AUTO/LTR/RTL separate paragraph.
 * @param line_gap The row spacing is 0 to 4096 physical pixels.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or text/memory/limit/resolver error.
 */
tkui_text_status tkui_text_block_create(tkui_text_font *font,
                                        const char *text,
                                        tkui_text_direction direction,
                                        int line_gap,
                                        tkui_text_block **result)
{
    return block_create(font, text, direction, line_gap, -1, 0, result);
}

/**
 * @brief Forms a block with graphem soft wrap and retains bidi of the entire paragraph.
 * @param font Borrowed font before return; not NULL.
 * @param text Borrowed UTF-8 with zero up to 65536 bytes; not NULL.
 * @param direction AUTO/LTR/RTL separate paragraph.
 * @param line_gap The row spacing is 0 to 4096 physical pixels.
 * @param maximum_width The width of the image can be from 0 to 64 million pixels.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK or text/memory/limit/resolver error; error reset result.
 */
tkui_text_status tkui_text_block_create_wrapped(tkui_text_font *font,
                                                const char *text,
                                                tkui_text_direction direction,
                                                int line_gap,
                                                int maximum_width,
                                                tkui_text_block **result)
{
    if (maximum_width < 0)
    {
        if (result)
        {
            *result = NULL;
        }
        return TKUI_TEXT_ARGUMENT;
    }
    return block_create(font, text, direction, line_gap, maximum_width, 0, result);
}

/**
 * @brief Forms a block by preferred Unicode breaks with an emergency graphem fit.
 * @param font Borrowed font before return; not NULL.
 * @param text Borrowed UTF-8 with zero before BLOCK_MAX_BYTES; not NULL.
 * @param direction AUTO/LTR/RTL of the source paragraph.
 * @param line_gap Additional space from 0 to 4096 pixels.
 * @param maximum_width The allowed width is from 0 to BLOCK_MAX_COORDINATE.
 * @param result Required possessive output, NULL on error.
 * @return OK or text/memory/limit/resolver error; source bytes and bidi are preserved.
 */
tkui_text_status tkui_text_block_create_unicode_wrapped(tkui_text_font *font,
                                                        const char *text,
                                                        tkui_text_direction direction,
                                                        int line_gap,
                                                        int maximum_width,
                                                        tkui_text_block **result)
{
    if (maximum_width < 0)
    {
        if (result)
        {
            *result = NULL;
        }
        return TKUI_TEXT_ARGUMENT;
    }
    return block_create(font, text, direction, line_gap, maximum_width, 1, result);
}

/**
 * @brief Copy bounds and row count.
 * @param block Borrowed block; not NULL.
 * @param result Required exit; saved on error.
 * @return OK or ARGUMENT, does not allocate memory.
 */
tkui_text_status tkui_text_block_measure(const tkui_text_block *block,
                                         tkui_text_block_metrics *result)
{
    if (!block || !result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = block->metrics;
    return TKUI_TEXT_OK;
}

/**
 * @brief Copy the source and visual geometry of a single row.
 * @param block Borrowed block; not NULL.
 * @param index The line number within line_count.
 * @param result Required exit; saved on error.
 * @return OK or ARGUMENT, does not allocate memory.
 */
tkui_text_status tkui_text_block_get_line(const tkui_text_block *block,
                                          size_t index,
                                          tkui_text_block_line *result)
{
    if (!block || !result || index >= block->metrics.line_count)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = block->lines[index].info;
    return TKUI_TEXT_OK;
}

/**
 * @brief Sets uniform string origins and clipping width without reshaping/reflow.
 * @param block A modifiable ready block; not NULL.
 * @param width The allowed width is 0 to 64 million physical pixels.
 * @param alignment LEFT/CENTER/RIGHT; oversized text retains its size and can have left<0.
 * @return OK or ARGUMENT without changing state; no memory is allocated.
 */
tkui_text_status tkui_text_block_set_alignment(tkui_text_block *block,
                                               int width,
                                               tkui_text_alignment alignment)
{
    size_t index;
    if (!block || width < 0 || width > BLOCK_MAX_COORDINATE || alignment < TKUI_TEXT_ALIGN_LEFT ||
        alignment > TKUI_TEXT_ALIGN_RIGHT)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    for (index = 0; index < block->metrics.line_count; ++index)
    {
        tkui_text_block_line *line = &block->lines[index].info;
        int difference = width - line->content_width;
        line->left = alignment == TKUI_TEXT_ALIGN_CENTER  ? difference / 2
                     : alignment == TKUI_TEXT_ALIGN_RIGHT ? difference
                                                          : 0;
        line->left -= line->content_left;
    }
    block->metrics.width = width;
    block->maximum_width = width;
    return TKUI_TEXT_OK;
}

/**
 * @brief Finds the first visible line and draws the visible range without changing the clip.
 * @param block Borrowed block; not NULL.
 * @param surface Changeable active framebuffer; not NULL.
 * @param x The left border of the block relative to the surface in physical pixels.
 * @param y The upper limit of the block relative to the surface in physical pixels.
 * @param rgb RGB color masks; colored glyphs retain their own colors.
 * @return OK or ARGUMENT if the surface/block is incorrect.
 */
tkui_text_status tkui_text_block_draw(
    const tkui_text_block *block, tkui_raster_surface *surface, int x, int y, uint32_t rgb)
{
    tkui_core_rect clip;
    tkui_raster_surface clipped;
    size_t first = 0, index;
    int64_t first_row, last_row;
    if (!block || !tkui_raster_internal_surface_clip(surface, &clip))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    first_row = (int64_t)clip.top - y;
    last_row = (int64_t)clip.bottom - y;
    if (clip.left >= clip.right || clip.top >= clip.bottom || first_row >= block->metrics.height ||
        last_row <= 0)
    {
        return TKUI_TEXT_OK;
    }

    clipped = *surface;
    clipped.clip = clip;
    if (block->maximum_width >= 0)
    {
        int64_t right = (int64_t)x + block->maximum_width;
        if (right <= clip.left || x >= clip.right)
        {
            return TKUI_TEXT_OK;
        }
        clipped.clip.left = x > clip.left ? x : clip.left;
        clipped.clip.right = right < clip.right ? (int)right : clip.right;
    }
    if (first_row > 0)
    {
        size_t end = block->metrics.line_count;
        /* Each line starts at or after the previous line's bottom, including blank lines. */
        while (first < end)
        {
            size_t middle = first + (end - first) / 2;
            const tkui_text_block_line *line = &block->lines[middle].info;
            if (line->top + line->metrics.height <= first_row)
            {
                first = middle + 1;
            }
            else
            {
                end = middle;
            }
        }
    }
    for (index = first; index < block->metrics.line_count; ++index)
    {
        const block_line *line = &block->lines[index];
        int64_t left = (int64_t)x + line->info.left;
        if (line->info.top >= last_row)
        {
            break;
        }
        if (left >= INT_MIN && left <= INT_MAX)
        {
            /* The line top is between y and clip.bottom, so it fits in int. */
            int top = y + line->info.top;
            tkui_text_status status =
                tkui_text_draw_surface(line->layout, &clipped, (int)left, top, rgb);
            if (status != TKUI_TEXT_OK)
            {
                return status;
            }
        }
    }
    return TKUI_TEXT_OK;
}

/**
 * @brief Finds the nearest string by binary search and converts the hit to the source UTF-8 bytes.
 * @param block Borrowed block; not NULL.
 * @param x Coordinate relative to the bounds of the block in physical pixels.
 * @param y Coordinate relative to the bounds of the block in physical pixels.
 * @param result Required exit; saved on error.
 * @return OK or ARGUMENT; extreme coordinates are limited to the nearest string.
 */
tkui_text_status tkui_text_block_hit(const tkui_text_block *block,
                                     int x,
                                     int y,
                                     tkui_text_block_caret *result)
{
    size_t first = 0, end;
    tkui_text_block_caret caret;
    tkui_text_status status;
    if (!block || !result)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    end = block->metrics.line_count;
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (block->lines[middle].info.top <= y)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    caret.line = first ? first - 1 : 0;
    if (caret.line + 1 < block->metrics.line_count)
    {
        const tkui_text_block_line *line = &block->lines[caret.line].info;
        int64_t bottom = (int64_t)line->top + line->metrics.height;
        int64_t next_top = block->lines[caret.line + 1].info.top;
        if ((int64_t)y > bottom && (int64_t)y - bottom > next_top - y)
        {
            ++caret.line;
        }
    }
    {
        int64_t local_x = (int64_t)x - block->lines[caret.line].info.left;
        int limited_x = local_x < INT_MIN ? INT_MIN : (local_x > INT_MAX ? INT_MAX : (int)local_x);
        status = tkui_text_hit_grapheme(block->lines[caret.line].layout, limited_x, &caret.caret);
    }
    if (status == TKUI_TEXT_OK)
    {
        caret.caret.byte_offset += block->lines[caret.line].info.first;
        *result = caret;
    }
    return status;
}

/**
 * @brief Converts the visual area of the string grapheme to the global UTF-8 range of the block.
 * @param block Borrowed block; not NULL.
 * @param x Physical x block, including external coordinates.
 * @param y Physical y block, string is selected by a common hit.
 * @param first Mandatory start output, separate from last; saved on error.
 * @param last Mandatory end output; saved on error.
 * @return OK or ARGUMENT; no allocations, origin alignment is applied once.
 */
tkui_text_status tkui_text_block_hit_range(
    const tkui_text_block *block, int x, int y, size_t *first, size_t *last)
{
    tkui_text_block_caret caret;
    tkui_text_status status;
    size_t local_first, local_last;
    const block_line *line;
    int64_t local_x;
    int limited_x;
    if (!first || !last || first == last)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    status = tkui_text_block_hit(block, x, y, &caret);
    if (status != TKUI_TEXT_OK)
    {
        return status;
    }
    line = &block->lines[caret.line];
    local_x = (int64_t)x - line->info.left;
    limited_x = local_x < INT_MIN ? INT_MIN : (local_x > INT_MAX ? INT_MAX : (int)local_x);
    status = tkui_text_hit_grapheme_range(line->layout, limited_x, &local_first, &local_last);
    if (status == TKUI_TEXT_OK)
    {
        *first = line->info.first + local_first;
        *last = line->info.first + local_last;
    }
    return status;
}

/**
 * @brief Converts the global graphem cart to a block row rectangle.
 * @param block Borrowed block; not NULL.
 * @param caret Borrowing position with global offset, not inside the translation line.
 * @param result Required exit; saved on error.
 * @return OK or ARGUMENT if the line/position/page is incorrect.
 */
tkui_text_status tkui_text_block_caret_geometry(const tkui_text_block *block,
                                                const tkui_text_block_caret *caret,
                                                tkui_text_rect *result)
{
    tkui_text_rect rectangle;
    tkui_text_caret local;
    const block_line *line;
    tkui_text_status status;
    if (!block || !caret || !result || caret->line >= block->metrics.line_count)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    line = &block->lines[caret->line];
    if (caret->caret.byte_offset < line->info.first || caret->caret.byte_offset > line->info.last)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    local = caret->caret;
    local.byte_offset -= line->info.first;
    status = tkui_text_grapheme_geometry(line->layout, &local, &rectangle.x);
    if (status == TKUI_TEXT_OK)
    {
        rectangle.x += line->info.left;
        rectangle.y = line->info.top;
        rectangle.width = 1;
        rectangle.height = line->info.metrics.height;
        *result = rectangle;
    }
    return status;
}

/**
 * @brief Checks the base boundary regardless of the presence of a visible cart/glyph.
 * @param block Borrowed non-empty string set; not NULL.
 * @param offset The checked source UTF-8 offset, may be behind/inside the separator.
 * @return 1 for the graphem boundary of the string content, otherwise 0; no allocations.
 */
static int block_selection_boundary(const tkui_text_block *block, size_t offset)
{
    size_t first = 0, end = block->metrics.line_count, ignored;
    const block_line *line;
    if (offset > block->metrics.byte_length)
    {
        return 0;
    }
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (block->lines[middle].info.first <= offset)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    line = &block->lines[first ? first - 1 : 0];
    if (offset > line->info.last)
    {
        return 0;
    }
    offset -= line->info.first;
    return tkui_text_selection_rects(line->layout, offset, offset, NULL, 0, &ignored) ==
           TKUI_TEXT_OK;
}

/**
 * @brief Retrieves the string from the global source boundary and soft wrap side.
 * @param block Borrowed block; not NULL.
 * @param caret Global graphem boundary and permitted side; not NULL.
 * @param result Required output; overlapping with caret allowed, error saves output.
 * @return OK or ARGUMENT; boundaries within the hard break are rejected without allocations.
 */
tkui_text_status tkui_text_block_locate(const tkui_text_block *block,
                                        const tkui_text_caret *caret,
                                        tkui_text_block_caret *result)
{
    size_t first = 0, end;
    tkui_text_block_caret found;
    tkui_text_rect ignored;
    if (!block || !caret || !result ||
        (caret->affinity != TKUI_TEXT_UPSTREAM && caret->affinity != TKUI_TEXT_DOWNSTREAM))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    end = block->metrics.line_count;
    while (first < end)
    {
        size_t middle = first + (end - first) / 2;
        if (block->lines[middle].info.first <= caret->byte_offset)
        {
            first = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    found.line = first ? first - 1 : 0;
    found.caret = *caret;
    if (found.line && caret->affinity == TKUI_TEXT_UPSTREAM &&
        block->lines[found.line].info.first == caret->byte_offset &&
        block->lines[found.line - 1].info.last == caret->byte_offset)
    {
        --found.line;
    }
    if (tkui_text_block_caret_geometry(block, &found, &ignored) != TKUI_TEXT_OK)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    *result = found;
    return TKUI_TEXT_OK;
}

/**
 * @brief Executes the visual command of the ready block, preserving global UTF-8 offsets.
 * @param block Borrowed block; not NULL.
 * @param caret Current valid cart; not NULL.
 * @param motion A physical arrow or line edge.
 * @param preferred_x The physical x block for the vertical command, otherwise ignored.
 * @param result Required output, alias allowed; error does not change output.
 * @return OK or ARGUMENT; the edges of the whole block do not cause a circle transition, no allocations.
 */
tkui_text_status tkui_text_block_move(const tkui_text_block *block,
                                      const tkui_text_block_caret *caret,
                                      tkui_text_block_motion motion,
                                      int preferred_x,
                                      tkui_text_block_caret *result)
{
    tkui_text_block_caret moved;
    tkui_text_rect geometry;
    const block_line *line;
    int target_x, step;
    if (!result || motion < TKUI_TEXT_BLOCK_LEFT || motion > TKUI_TEXT_BLOCK_END ||
        tkui_text_block_caret_geometry(block, caret, &geometry) != TKUI_TEXT_OK)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    moved = *caret;
    line = &block->lines[caret->line];
    if (motion == TKUI_TEXT_BLOCK_LEFT || motion == TKUI_TEXT_BLOCK_RIGHT)
    {
        tkui_text_caret local = caret->caret, next;
        int direction = motion == TKUI_TEXT_BLOCK_LEFT ? -1 : 1;
        local.byte_offset -= line->info.first;
        tkui_text_move_grapheme(line->layout, &local, direction, &next);
        if (next.byte_offset != local.byte_offset || next.affinity != local.affinity)
        {
            moved.caret = next;
            moved.caret.byte_offset += line->info.first;
            *result = moved;
            return TKUI_TEXT_OK;
        }
        /* The direction of the original paragraph is retained for the soft-wrap line. */
        step = tkui_text_layout_direction(line->layout) == TKUI_TEXT_RTL ? -direction : direction;
        target_x = direction < 0 ? INT_MAX : INT_MIN;
    }
    else if (motion == TKUI_TEXT_BLOCK_UP || motion == TKUI_TEXT_BLOCK_DOWN)
    {
        step = motion == TKUI_TEXT_BLOCK_UP ? -1 : 1;
        target_x = preferred_x;
    }
    else
    {
        step = 0;
        target_x = motion == TKUI_TEXT_BLOCK_HOME ? INT_MIN : INT_MAX;
    }
    if ((step < 0 && moved.line == 0) || (step > 0 && moved.line + 1 == block->metrics.line_count))
    {
        *result = moved;
        return TKUI_TEXT_OK;
    }
    if (step < 0)
    {
        --moved.line;
    }
    else if (step > 0)
    {
        ++moved.line;
    }
    return tkui_text_block_hit(block, target_x, block->lines[moved.line].info.top, result);
}

/**
 * @brief Checks the exact fit of the original offset in the pre-tested word map.
 * @param boundaries Borrowed strictly increasing map; not NULL.
 * @param count Number of elements not less than 1.
 * @param offset The original byte offset.
 * @return 1 if exact match, otherwise 0; no allocations.
 */
static int block_word_boundary(const size_t *boundaries, size_t count, size_t offset)
{
    size_t low = 0, end = count;
    while (low < end)
    {
        size_t middle = low + (end - low) / 2;
        if (boundaries[middle] < offset)
        {
            low = middle + 1;
        }
        else
        {
            end = middle;
        }
    }
    return low < count && boundaries[low] == offset;
}

/**
 * @brief Finds the visual word boundary without sequential steps of each grapheme.
 * @param block Borrowed block; not NULL.
 * @param caret Borrowed global cart; not NULL.
 * @param boundaries Borrowed global word/grapheme map with 0 and end; not NULL.
 * @param count Number of map elements, not less than 1.
 * @param direction -1 left, +1 right physically.
 * @param result Required exit, allows alias; saved on error.
 * @return OK or navigation error; map is checked entirely before writing, no allocations.
 */
tkui_text_status tkui_text_block_move_words(const tkui_text_block *block,
                                            const tkui_text_block_caret *caret,
                                            const size_t *boundaries,
                                            size_t count,
                                            int direction,
                                            tkui_text_block_caret *result)
{
    tkui_text_block_caret position, next, edge;
    tkui_text_rect geometry;
    size_t index;
    tkui_text_block_motion motion = direction < 0 ? TKUI_TEXT_BLOCK_LEFT : TKUI_TEXT_BLOCK_RIGHT;
    if (!result || !boundaries || !count || (direction != -1 && direction != 1) ||
        tkui_text_block_caret_geometry(block, caret, &geometry) != TKUI_TEXT_OK ||
        boundaries[0] != 0 || boundaries[count - 1] != block->metrics.byte_length)
    {
        return TKUI_TEXT_ARGUMENT;
    }
    for (index = 0; index < count; ++index)
    {
        if ((index && boundaries[index] <= boundaries[index - 1]) ||
            !block_selection_boundary(block, boundaries[index]))
        {
            return TKUI_TEXT_ARGUMENT;
        }
    }
    position = *caret;
    for (index = 0; index < block->metrics.line_count; ++index)
    {
        const block_line *line = &block->lines[position.line];
        tkui_text_caret local = position.caret, moved;
        tkui_text_status status;
        local.byte_offset -= line->info.first;
        status = tkui_text_move_boundaries(
            line->layout, &local, boundaries, count, line->info.first, direction, &moved);
        if (status != TKUI_TEXT_OK)
        {
            return status;
        }
        if (moved.byte_offset != local.byte_offset || moved.affinity != local.affinity)
        {
            next = position;
            next.caret = moved;
            next.caret.byte_offset += line->info.first;
            *result = next;
            return TKUI_TEXT_OK;
        }
        status = tkui_text_block_move(
            block, &position, direction < 0 ? TKUI_TEXT_BLOCK_HOME : TKUI_TEXT_BLOCK_END, 0, &edge);
        if (status == TKUI_TEXT_OK)
        {
            status = tkui_text_block_move(block, &edge, motion, 0, &next);
        }
        if (status != TKUI_TEXT_OK)
        {
            /* Do not read navigation outputs if the lower level has rejected the position. */
            return status;
        }
        if (next.line == position.line)
        {
            *result = edge;
            return TKUI_TEXT_OK;
        }
        /* Soft wrap inside the word is omitted entirely, hard break remains a separate segment. */
        if (block_word_boundary(boundaries, count, next.caret.byte_offset))
        {
            *result = next;
            return TKUI_TEXT_OK;
        }
        position = next;
    }
    *result = position;
    return TKUI_TEXT_OK;
}

/**
 * @brief Collects an atomic snapshot of the multiline logical selection areas.
 * @param block Borrowed block; not NULL, memory is not changed.
 * @param anchor The source graphem boundary outside the hard break.
 * @param caret Source graphem boundary outside hard break; reverse order allowed.
 * @param rectangles Output array or NULL for counting; geometry without clipping.
 * @param capacity The array capacity in rectangles; if it is not enough, the array is preserved.
 * @param required Mandatory output of number of fields, saved in case of error.
 * @return OK or ARGUMENT; no allocations, newline-only range does not create areas.
 */
tkui_text_status tkui_text_block_selection_rects(const tkui_text_block *block,
                                                 size_t anchor,
                                                 size_t caret,
                                                 tkui_text_rect *rectangles,
                                                 size_t capacity,
                                                 size_t *required)
{
    size_t index, total = 0, written = 0;
    if (!block || !required || !block_selection_boundary(block, anchor) ||
        !block_selection_boundary(block, caret))
    {
        return TKUI_TEXT_ARGUMENT;
    }
    if (anchor > caret)
    {
        size_t temporary = anchor;
        anchor = caret;
        caret = temporary;
    }
    for (index = 0; index < block->metrics.line_count; ++index)
    {
        const block_line *line = &block->lines[index];
        size_t first = anchor > line->info.first ? anchor : line->info.first;
        size_t last = caret < line->info.last ? caret : line->info.last;
        if (first < last)
        {
            size_t count;
            tkui_text_selection_rects(
                line->layout, first - line->info.first, last - line->info.first, NULL, 0, &count);
            total += count;
        }
    }
    if (rectangles && capacity >= total)
    {
        /* First all counting: even the last short section does not leave a partial shot. */
        for (index = 0; index < block->metrics.line_count; ++index)
        {
            const block_line *line = &block->lines[index];
            size_t first = anchor > line->info.first ? anchor : line->info.first;
            size_t last = caret < line->info.last ? caret : line->info.last;
            if (first < last)
            {
                size_t count, rectangle;
                tkui_text_selection_rects(line->layout,
                                          first - line->info.first,
                                          last - line->info.first,
                                          rectangles + written,
                                          capacity - written,
                                          &count);
                for (rectangle = 0; rectangle < count; ++rectangle)
                {
                    rectangles[written + rectangle].y += line->info.top;
                    rectangles[written + rectangle].x += line->info.left;
                }
                written += count;
            }
        }
    }
    *required = total;
    return TKUI_TEXT_OK;
}
