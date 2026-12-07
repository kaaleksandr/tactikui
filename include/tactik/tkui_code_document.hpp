/** @file tkui_code_document.hpp @brief Read editor document via C++14 API. */
#ifndef TACTIK_TKUI_CODE_DOCUMENT_HPP
#define TACTIK_TKUI_CODE_DOCUMENT_HPP

#include "tkui_code_syntax.h"

namespace tactik
{
/**
 * @brief Borrowing representation of the text model in the UI thread.
 * @note The editor's changes are visible to all copies of the presentation. The owner of the
 * document must remain alive until each access is completed.
 */
class code_document_view
{
    const tkui_code_document *document_;

public:
    /**
     * @brief Saves the document without transferring ownership.
     * @param document The current thread document or nullptr for an empty view.
     * @return Does not return anything, creates a read-only link.
     */
    explicit code_document_view(const tkui_code_document *document = nullptr) noexcept
        : document_(document)
    {
    }

    /**
     * @brief Checks the document for existence.
     * @return true if a non-empty pointer was passed at creation.
     */
    explicit operator bool() const noexcept
    {
        return document_ != nullptr;
    }

    /**
     * @brief Reads the current rules of document entry.
     * @return Borrowing configuration before rules are replaced or documents are deleted; NULL for
     *     NULL.
     */
    const tkui_code_editing_rules *editing_rules() const noexcept
    {
        return tkui_code_document_editing_rules(document_);
    }

    /**
     * @brief Converts a byte position to a UTF-16 string and column without allocating memory.
     * @param offset UTF-8 offset on the scalar border; within CRLF position is prohibited.
     * @param result Required exit; saved if error.
     * @return OK or ARGUMENT; the boundary of the scalar can be within the grapheme.
     */
    tkui_status to_utf16(size_t offset, tkui_code_position_utf16 &result) const noexcept
    {
        return tkui_code_document_to_utf16(document_, offset, &result);
    }

    /**
     * @brief Converts the UTF-16 position to a byte offset without rounding and memory allocation.
     * @param position Row and column from zero, not beyond the end of the row contents.
     * @param offset Required output in UTF-8 bytes; saved on error.
     * @return OK or ARGUMENT, including within the surrogate pair; the boundaries of the graph are
     *     not checked.
     */
    tkui_status from_utf16(tkui_code_position_utf16 position, size_t &offset) const noexcept
    {
        return tkui_code_document_from_utf16(document_, position, &offset);
    }

    /**
     * @brief Returns the size of UTF-8 text.
     * @return The number of bytes without a terminating NUL, 0 for NULL.
     */
    size_t length() const noexcept
    {
        return tkui_code_document_length(document_);
    }

    /**
     * @brief Counts strings, including the empty one after the final LF.
     * @return Number of lines, at least one for live document, 0 for NULL.
     */
    size_t line_count() const noexcept
    {
        return tkui_code_document_line_count(document_);
    }

    /**
     * @brief Finds the beginning of a string.
     * @param line The logical string number from zero.
     * @return Byte offset; returns length after the last line.
     */
    size_t line_start(size_t line) const noexcept
    {
        return tkui_code_document_line_start(document_, line);
    }

    /**
     * @brief Finds the end of the string contents before LF or CRLF.
     * @param line The logical string number from zero.
     * @return Byte offset limited by document length.
     */
    size_t line_end(size_t line) const noexcept
    {
        return tkui_code_document_line_end(document_, line);
    }

    /**
     * @brief Finds a string by byte offset.
     * @param offset Byte offset from the beginning of the document.
     * @return Line number from zero, offsets after end are limited by length.
     */
    size_t line_at(size_t offset) const noexcept
    {
        return tkui_code_document_line_at(document_, offset);
    }

    /**
     * @brief Finds the number of the grapheme within the string.
     * @param offset Byte offset from the beginning of the document.
     * @return Column from zero; inside a graphem returns its beginning.
     */
    size_t column(size_t offset) const noexcept
    {
        return tkui_code_document_column(document_, offset);
    }

    /**
     * @brief Finds the byte boundary by row and column.
     * @param line The logical string number from zero.
     * @param column Column in grapheme from zero, limited by the end of the line.
     * @return Offset relative to the beginning of the document.
     */
    size_t offset(size_t line, size_t column) const noexcept
    {
        return tkui_code_document_offset(document_, line, column);
    }

    /**
     * @brief Determines the column based on tab positions.
     * @param offset Byte shift, inside the grapheme is rounded to the left.
     * @return Column from zero, ordinary grapheme occupies one cell.
     */
    size_t visual_column(size_t offset) const noexcept
    {
        return tkui_code_document_visual_column(document_, offset);
    }

    /**
     * @brief Finds a position in a column with an expanded tab.
     * @param line A logical string from zero.
     * @param column Column from zero, inside the tab is rounded to its beginning.
     * @return The byte limit of a grapheme, limited by the end of the string.
     */
    size_t visual_offset(size_t line, size_t column) const noexcept
    {
        return tkui_code_document_visual_offset(document_, line, column);
    }

    /**
     * @brief Finds the next graphem boundary, including a single transition through CRLF.
     * @param offset Byte offset from the beginning of the document.
     * @return Move the nearest border to the right or end of the document.
     */
    size_t next(size_t offset) const noexcept
    {
        return tkui_code_document_next(document_, offset);
    }

    /**
     * @brief Finds the previous graphem boundary.
     * @param offset Byte offset from the beginning of the document.
     * @return Move the nearest left border or the beginning of the document.
     */
    size_t previous(size_t offset) const noexcept
    {
        return tkui_code_document_previous(document_, offset);
    }

    /**
     * @brief Reads a non-space Unicode segment without changing the selections.
     * @param offset Byte shift on the grapheme border.
     * @param range Gets the straight range in bytes; if no segment, both boundaries are equal
     *     to offset. If failed, it is preserved.
     * @return TKUI_OK either argument or memory error.
     */
    tkui_status word_range(size_t offset, tkui_code_selection &range) const noexcept
    {
        return tkui_code_document_word_range(document_, offset, &range);
    }

    /**
     * @brief Copy an arbitrary range of bytes without allocating memory.
     * @param offset Byte offset from the beginning of the document.
     * @param out Caller code buffer; NULL if capacity is zero.
     * @param capacity Capacity in bytes; no terminating NUL is added.
     * @return The number of bytes copied to the end of the text, 0 if error.
     */
    size_t read(size_t offset, char *out, size_t capacity) const noexcept
    {
        return tkui_code_document_read(document_, offset, out, capacity);
    }

    /**
     * @brief Returns the content generation for background parser.
     * @return A number from 1, 0 for NULL; the cart movement preserves it.
     */
    uint64_t revision() const noexcept
    {
        return tkui_code_document_revision(document_);
    }

    /**
     * @brief Returns the generation of a set of carts and selections.
     * @return Number from 1, if NULL returns 0.
     */
    uint64_t selection_revision() const noexcept
    {
        return tkui_code_document_selection_revision(document_);
    }

    /**
     * @brief Describes the byte range of the last change relative to the previous generation.
     * @param start Compulsory exit of the common starting position.
     * @param old_end Mandatory end of the old text.
     * @param new_end Mandatory end in the new text.
     * @return true if change and all outputs are present, otherwise 0.
     */
    bool change(size_t &start, size_t &old_end, size_t &new_end) const noexcept
    {
        return tkui_code_document_change(document_, &start, &old_end, &new_end) != 0;
    }

    /**
     * @brief Counts independent selections, including empty carts.
     * @return Number of selections in document order, 0 for NULL.
     */
    size_t selection_count() const noexcept
    {
        return tkui_code_document_selection_count(document_);
    }

    /**
     * @brief Returns the directional selection by index.
     * @param index Index from zero.
     * @return Copy selection, zero selection on error.
     */
    tkui_code_selection selection(size_t index) const noexcept
    {
        return tkui_code_document_selection(document_, index);
    }

    /**
     * @brief Returns the width of the tab for rendering.
     * @return Tab width in columns, 4 for NULL.
     */
    unsigned tab_width() const noexcept
    {
        return tkui_code_document_tab_width(document_);
    }

    /**
     * @brief Finds the first longest match starting from the given byte.
     * @param pattern UTF-8 pattern with zero. RegEx supports groups, |, [], [^], ranges,
     * period, ^/$ by lines, *+?, shielding and the \d, \w, \s (ASCII) classes.
     * @param flags TKUI_CODE_SEARCH_* bits; case mapping is Unicode simple fold.
     * @param from Byte start search from zero to length, at the border of the UTF-8 scalar.
     * @param start Requires the first byte of the match output.
     * @param end The mandatory output of the first byte after the match, can be equal to start.
     * @return 1 for match, 0 if not found, -1 for incorrect input or memory error.
     */
    int search(
        const char *pattern, unsigned flags, size_t from, size_t &start, size_t &end) const noexcept
    {
        return tkui_code_search(document_, pattern, flags, from, &start, &end);
    }

    /**
     * @brief Matches the nearest end to the left and selects the longest end if the ends are equal.
     * @param pattern Borrowed UTF-8 pattern with a terminating NUL, not nullptr.
     * @param flags TKUI_CODE_SEARCH_* bits.
     * @param before The maximum byte of the end of the match, at the UTF-8 scalar boundary.
     * @param start The output of the first match byte, separate from the end.
     * @param end The output of the first byte after the match, separate from start.
     * @return 1 for match, 0 for absence, -1 for incorrect input or memory error.
     */
    int search_previous(const char *pattern,
                        unsigned flags,
                        size_t before,
                        size_t &start,
                        size_t &end) const noexcept
    {
        return tkui_code_search_previous(document_, pattern, flags, before, &start, &end);
    }

    /**
     * @brief Counts non-intersecting matches on one image and with one machine.
     * @param pattern UTF-8 pattern with zero, as in search.
     * @param flags TKUI_CODE_SEARCH_* flags.
     * @param count Mandatory output of the exact number of matches; saved on error.
     * @return true on success, false on template/memory error.
     */
    bool count_matches(const char *pattern, unsigned flags, size_t &count) const noexcept
    {
        return tkui_code_count_matches(document_, pattern, flags, &count) != 0;
    }
};
}
#endif
