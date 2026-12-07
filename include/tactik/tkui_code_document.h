/** @file tkui_code_document.h @brief A multiline UTF-8 code editor document. */
#ifndef TACTIK_TKUI_CODE_DOCUMENT_H
#define TACTIK_TKUI_CODE_DOCUMENT_H
#include "tui.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief A document with separable text fragments; belongs to one UI thread. */
typedef struct tkui_code_document tkui_code_document;

/** @brief A pair of single printable ASCII characters for autoclosing and bordering the selection. */
typedef struct tkui_code_auto_pair
{
    char open;
    char close;
} tkui_code_auto_pair;

/**
 * @brief Rules for comment and pair input, independent of highlighting and indentation width.
 * @note Strings - strict UTF-8 up to 128 bytes long, without control characters and end spaces.
 * NULL or empty string disables line_comment. Block separators are specified in pairs or both
 * are disabled. Up to 32 autopair of printable ASCII punctuation with unique opens are allowed.
 * All pointers are borrowed only until returned by setter; the init output uses static data.
 */
typedef struct tkui_code_editing_rules
{
    const char *line_comment;
    const char *block_comment_start;
    const char *block_comment_end;
    const tkui_code_auto_pair *auto_pairs;
    size_t auto_pair_count;
} tkui_code_editing_rules;

/**
 * @brief Fills in C/C++: // rules, block comment, and five standard autopair.
 * @param result Required output with static borrowed pointers, not NULL.
 * @return OK or ARGUMENT for NULL; no memory is allocated.
 */
tkui_status tkui_code_editing_rules_init(tkui_code_editing_rules *result);

/**
 * @brief Atomically copies input rules without changing text, selections, and history.
 * @param d A non-null, borrowed document on its UI thread.
 * @param rules Borrowing configuration from tkui_code_editing_rules; NULL restores C/C++ rules.
 *     Indent widths and configure flags are preserved.
 * @return OK, ARGUMENT or MEMORY; rejecting preserves the previous rules. Ends the call group.
 */
tkui_status tkui_code_document_set_editing_rules(tkui_code_document *d,
                                                 const tkui_code_editing_rules *rules);

/**
 * @brief Reads the current rules of document entry.
 * @param d Borrowed UI thread document or NULL.
 * @return Borrowing configuration before rules are replaced or documents are deleted; NULL for
 *     NULL.
 */
const tkui_code_editing_rules *tkui_code_document_editing_rules(const tkui_code_document *d);

/** @brief Orientation of the UTF-8 bytes on the boundaries of the graph. */
typedef struct tkui_code_selection
{
    size_t anchor;
    size_t caret;
} tkui_code_selection;

/** @brief Protocol position: line from zero and column in UTF-16 code units. */
typedef struct tkui_code_position_utf16
{
    size_t line;
    size_t character;
} tkui_code_position_utf16;

/** @brief Replace the semi-open UTF-8 range in the source coordinates of the packet. */
typedef struct tkui_code_text_edit
{
    size_t first;
    size_t last;
    const char *text; /**< Borrowing strict UTF-8 with zero before return; not NULL. */
} tkui_code_text_edit;

/**
 * @brief Converts a byte position to a UTF-16 string and column without allocating memory.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset UTF-8 offset on the scalar border; within CRLF position is prohibited.
 * @param result Required exit; saved if error.
 * @return OK or ARGUMENT; the boundary of the scalar can be within the grapheme.
 */
tkui_status tkui_code_document_to_utf16(const tkui_code_document *d,
                                        size_t offset,
                                        tkui_code_position_utf16 *result);

/**
 * @brief Converts the UTF-16 position to a byte offset without rounding and memory allocation.
 * @param d A non-null, borrowed document on its UI thread.
 * @param position Row and column from zero, not beyond the end of the row contents.
 * @param offset Required output in UTF-8 bytes; saved on error.
 * @return OK or ARGUMENT, including within the surrogate pair; the boundaries of the graph are not
 *     checked.
 */
tkui_status tkui_code_document_from_utf16(const tkui_code_document *d,
                                          tkui_code_position_utf16 position,
                                          size_t *offset);

/**
 * @brief Apply a batch of overrides with one undo operation, replacing existing selections.
 * @param d A non-null, borrowed document on its UI thread.
 * @param edits Borrowing array; NULL is allowed only if count=0. The order is arbitrary. The
 *     source text ranges lie on the bounds of the graph, do not intersect and have different
 *     firsts. Empty inserts are ignored after the ranges are checked. The inner positions of
 *     the selections are moved to the end of the replacement; the resulting positions are
 *     rounded to the right to the bounds of the graph.
 * @param count Number of replacements. Zero does not change text, selections, history, and
 *     revisions.
 * @param expected_revision Expected revision of the text; 0 disables the obsolescence check.
 * @return OK, ARGUMENT for invalid data/UTF-8, VALIDATION for outdated revision or MEMORY. On
 *     failure, text, selections, history, and revisions are preserved.
 */
tkui_status tkui_code_document_apply_edits(tkui_code_document *d,
                                           const tkui_code_text_edit *edits,
                                           size_t count,
                                           uint64_t expected_revision);

/** @brief Navigation, editing, and history commands. */
typedef enum tkui_code_command
{
    TKUI_CODE_LEFT,
    TKUI_CODE_RIGHT,
    TKUI_CODE_UP,
    TKUI_CODE_DOWN,
    TKUI_CODE_HOME, /**< To the first character after the indent; repeat to the beginning of the line. */
    TKUI_CODE_END,
    TKUI_CODE_DOC_HOME,
    TKUI_CODE_DOC_END,
    TKUI_CODE_BACKSPACE,
    TKUI_CODE_DELETE,
    TKUI_CODE_NEWLINE,
    /** @brief Inserts a tab at the carts or increases the indent of the selection lines. */
    TKUI_CODE_TAB,
    TKUI_CODE_COMMENT, /**< Toggles the configured line comment. */
    TKUI_CODE_SELECT_ALL,
    TKUI_CODE_UNDO,
    TKUI_CODE_REDO,
    TKUI_CODE_WORD_LEFT,
    TKUI_CODE_WORD_RIGHT,
    /** @brief Decrease the indent of the cart and selection lines to the previous tab position. */
    TKUI_CODE_OUTDENT,
    /** @brief Toggles block comment while preserving the direction of selections. */
    TKUI_CODE_BLOCK_COMMENT,
    /** @brief Delete selection or text to the previous border Ctrl+Left. */
    TKUI_CODE_DELETE_WORD_LEFT,
    /** @brief Delete the selection or text to the next border Ctrl+Right. */
    TKUI_CODE_DELETE_WORD_RIGHT,
    /** @brief Removes the affected logical strings along with the string translation. */
    TKUI_CODE_DELETE_LINES,
    /** @brief Highlights the word in the empty carts or adds the next literal match. */
    TKUI_CODE_SELECT_NEXT_OCCURRENCE,
    /** @brief Highlights all non-intersecting literal occurrences of the first highlight/word. */
    TKUI_CODE_SELECT_ALL_OCCURRENCES,
    /** @brief Selects full lines; repeat extends the full selection one line down. */
    TKUI_CODE_SELECT_LINES,
    /** @brief Inserts a line below each row of the cart, preserving the text and auto-indent. */
    TKUI_CODE_INSERT_LINE_BELOW,
    /** @brief Inserts a line above each row in the cart, preserving the text and auto-indent. */
    TKUI_CODE_INSERT_LINE_ABOVE,
    /** @brief Merges the selected lines or the current one with the next one, removing the indentation at the junction. */
    TKUI_CODE_JOIN_LINES,
    /** @brief Replaces the selections with carriages at the end of each affected logical row. */
    TKUI_CODE_CURSORS_AT_LINE_ENDS,
    /** @brief Moves the blocks of the selected rows up one row. */
    TKUI_CODE_MOVE_LINES_UP,
    /** @brief Moves the blocks of the selected rows one row down. */
    TKUI_CODE_MOVE_LINES_DOWN,
    /** @brief Copy the blocks of selected rows up and move the selections in the copies. */
    TKUI_CODE_COPY_LINES_UP,
    /** @brief Copy the blocks of selected rows down and move the selections in the copies. */
    TKUI_CODE_COPY_LINES_DOWN,
    /** @brief Removes tail ASCII spaces and TABs in all strings in one transaction. */
    TKUI_CODE_TRIM_TRAILING_WHITESPACE,
    /** @brief Sorts the selected string blocks by increasing Unicode code points. */
    TKUI_CODE_SORT_LINES_ASCENDING,
    /** @brief Sorts the selected string blocks in descending order of Unicode code points. */
    TKUI_CODE_SORT_LINES_DESCENDING,
    /** @brief Reverses the row order of multiline selections. */
    TKUI_CODE_REVERSE_LINES,
    /** @brief Removes duplicate rows from selected blocks, keeping the first occurrences. */
    TKUI_CODE_DELETE_DUPLICATE_LINES,
    /** @brief Convert leading ASCII spaces/TABs of all lines to spaces. */
    TKUI_CODE_INDENTATION_TO_SPACES,
    /** @brief Convert leading ASCII spaces/TABs of all lines to TABs and the remaining spaces. */
    TKUI_CODE_INDENTATION_TO_TABS,
    /** @brief Converts all LF/CRLF string translations to LF in one transaction. */
    TKUI_CODE_EOL_TO_LF,
    /** @brief Converts all LF/CRLF string translations to CRLF in one transaction. */
    TKUI_CODE_EOL_TO_CRLF,
    /** @brief Removes the selection or text to the beginning of the line, on its border is the previous EOL. */
    TKUI_CODE_DELETE_TO_LINE_START,
    /** @brief Removes the selection or text to the end of the line, at its border - the next EOL. */
    TKUI_CODE_DELETE_TO_LINE_END,
    TKUI_CODE_WORD_PART_LEFT, /**< Move left across parts of ASCII names and Unicode word boundaries. */
    TKUI_CODE_WORD_PART_RIGHT, /**< Move right over parts of the name; extend preserves the anchor. */
    TKUI_CODE_DELETE_WORD_PART_LEFT, /**< Remove part of the name from the left or exact selection. */
    TKUI_CODE_DELETE_WORD_PART_RIGHT, /**< Remove the right part of the name with one common undo. */
    TKUI_CODE_ADD_CURSOR_ABOVE,       /**< Adds a cart above the topmost cart. */
    TKUI_CODE_ADD_CURSOR_BELOW,       /**< Adds a cart below the lowest cart. */
    TKUI_CODE_REMOVE_SECONDARY_CURSORS, /**< Saves only the selection with index 0. */
    TKUI_CODE_TRANSPOSE_CHARACTERS, /**< Changes the adjacent grapheme of empty carts with one undo. */
    TKUI_CODE_MOVE_SELECTION_TO_NEXT_OCCURRENCE, /**< Moves the last selection to match. */
    TKUI_CODE_INSERT_FINAL_NEWLINE, /**< Adds a missing translation in a non-empty document. */
    TKUI_CODE_TRIM_FINAL_NEWLINES,  /**< Removes extra blank lines at the end of the document. */
    TKUI_CODE_CURSOR_UNDO,          /**< Restores previous allocations of the current version. */
    TKUI_CODE_ADD_LINE_COMMENT,     /**< Adds a comment prefix to the affected lines. */
    TKUI_CODE_REMOVE_LINE_COMMENT,  /**< Removes one prefix from each of the affected rows. */
    TKUI_CODE_DUPLICATE_SELECTION,  /**< Duplicates selections or rows of empty carts. */
    TKUI_CODE_SELECT_PREVIOUS_OCCURRENCE,            /**< Adds the previous literal match. */
    TKUI_CODE_MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE, /**< Moves the selection backward. */
    TKUI_CODE_FIND_NEXT_SELECTED,                    /**< Selects one next literal occurrence. */
    TKUI_CODE_FIND_PREVIOUS_SELECTED, /**< Selects one previous literal occurrence. */
    TKUI_CODE_CURSOR_REDO,            /**< Returns the selections after the carts are undone. */
    TKUI_CODE_EXPAND_SELECTION,       /**< Extends selections to words, lines, and documents. */
    TKUI_CODE_SHRINK_SELECTION        /**< Cancels the last sequential expansion. */
} tkui_code_command;

/**
 * @brief Creates an editor with a cart at the beginning of the document.
 * @param text Borrowing UTF-8 string with a terminating NUL, not NULL.
 * @param out Required exit, ownership passed to caller, NULL on error.
 * @return OK, ARGUMENT for incorrect UTF-8 or MEMORY.
 */
tkui_status tkui_code_document_create(const char *text, tkui_code_document **out);
/**
 * @brief Releases the document with all history entries.
 * @param d The document to be transferred is either NULL.
 * @return Nothing returns, frees up resources.
 */
void tkui_code_document_destroy(tkui_code_document *d);
/**
 * @brief Loads new text, clears the history and puts one cart at the beginning.
 * @param d A non-null, borrowed document on its UI thread.
 * @param text Borrowing UTF-8 string with a terminating NUL, not NULL.
 * @return OK, ARGUMENT or MEMORY, if error the document is saved.
 */
tkui_status tkui_code_document_set_text(tkui_code_document *d, const char *text);
/**
 * @brief Returns the size of UTF-8 text.
 * @param d A non-null, borrowed document on its UI thread.
 * @return The number of bytes without a terminating NUL, 0 for NULL.
 */
size_t tkui_code_document_length(const tkui_code_document *d);
/**
 * @brief Counts strings, including the empty one after the final LF.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Number of lines, at least one for live document, 0 for NULL.
 */
size_t tkui_code_document_line_count(const tkui_code_document *d);
/**
 * @brief Finds the beginning of a string.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The logical string number from zero.
 * @return Byte offset; returns length after the last line.
 */
size_t tkui_code_document_line_start(const tkui_code_document *d, size_t line);
/**
 * @brief Finds the end of the string contents before LF or CRLF.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The logical string number from zero.
 * @return Byte offset limited by document length.
 */
size_t tkui_code_document_line_end(const tkui_code_document *d, size_t line);
/**
 * @brief Finds a string by byte offset.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Line number from zero, offsets after end are limited by length.
 */
size_t tkui_code_document_line_at(const tkui_code_document *d, size_t offset);
/**
 * @brief Finds the number of the grapheme within the string.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Column from zero; inside a graphem returns its beginning.
 */
size_t tkui_code_document_column(const tkui_code_document *d, size_t offset);
/**
 * @brief Finds the byte boundary by row and column.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line The logical string number from zero.
 * @param column Column in grapheme from zero, limited by the end of the line.
 * @return Offset relative to the beginning of the document.
 */
size_t tkui_code_document_offset(const tkui_code_document *d, size_t line, size_t column);

/**
 * @brief Finds the byte boundary by the number of graphs from the edge of the entire document.
 * @param d The borrowed UI thread document or NULL for empty text.
 * @param distance A non-negative number is a graphem; CRLF is considered a single graphem.
 * @param from_end A non-zero value counts from the end, a zero value from the beginning.
 * @return UTF-8 offset in bytes; returns the opposite edge if out of range.
 */
size_t tkui_code_document_grapheme_offset(const tkui_code_document *d,
                                          size_t distance,
                                          int from_end);
/**
 * @brief Determines the column based on tab positions.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte shift, inside the grapheme is rounded to the left.
 * @return Column from zero, ordinary grapheme occupies one cell.
 */
size_t tkui_code_document_visual_column(const tkui_code_document *d, size_t offset);
/**
 * @brief Finds a position in a column with an expanded tab.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line A logical string from zero.
 * @param column Column from zero, inside the tab is rounded to its beginning.
 * @return The byte limit of a grapheme, limited by the end of the string.
 */
size_t tkui_code_document_visual_offset(const tkui_code_document *d, size_t line, size_t column);
/**
 * @brief Finds the next graphem boundary, including a single transition through CRLF.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Move the nearest border to the right or end of the document.
 */
size_t tkui_code_document_next(const tkui_code_document *d, size_t offset);
/**
 * @brief Finds the previous graphem boundary.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @return Move the nearest left border or the beginning of the document.
 */
size_t tkui_code_document_previous(const tkui_code_document *d, size_t offset);
/**
 * @brief Returns a non-space Unicode segment around a position without changing the selections.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document at the grapheme border.
 * @param range Mandatory output of the straight UTF-8 range. If no segment, both boundaries are
 *     equal to offset. If failed, the output is preserved.
 * @return OK or argument or memory error. At the segment boundary, the right segment is
 *     selected, at the end of the logical string, the last segment of this string.
 */
tkui_status tkui_code_document_word_range(const tkui_code_document *d,
                                          size_t offset,
                                          tkui_code_selection *range);
/**
 * @brief Copy an arbitrary range of bytes without allocating memory.
 * @param d A non-null, borrowed document on its UI thread.
 * @param offset Byte offset from the beginning of the document.
 * @param out Caller code buffer; NULL if capacity is zero.
 * @param capacity Capacity in bytes; no terminating NUL is added.
 * @return The number of bytes copied to the end of the text, 0 if error.
 */
size_t tkui_code_document_read(const tkui_code_document *d,
                               size_t offset,
                               char *out,
                               size_t capacity);
/**
 * @brief Returns the content generation for background parser.
 * @param d A non-null, borrowed document on its UI thread.
 * @return A number from 1, 0 for NULL; the cart movement preserves it.
 */
uint64_t tkui_code_document_revision(const tkui_code_document *d);
/**
 * @brief Returns the generation of a set of carts and selections.
 * @param d Borrowed document, NULL allowed.
 * @return Number from 1, if NULL returns 0.
 */
uint64_t tkui_code_document_selection_revision(const tkui_code_document *d);
/**
 * @brief Describes the byte range of the last change relative to the previous generation.
 * @param d A non-null, borrowed document on its UI thread.
 * @param start Compulsory exit of the common starting position.
 * @param old_end Mandatory end of the old text.
 * @param new_end Mandatory end in the new text.
 * @return 1 if there is a change and all outputs, otherwise 0.
 */
int tkui_code_document_change(const tkui_code_document *d,
                              size_t *start,
                              size_t *old_end,
                              size_t *new_end);
/**
 * @brief Counts independent selections, including empty carts.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Number of selections in document order, 0 for NULL.
 */
size_t tkui_code_document_selection_count(const tkui_code_document *d);
/**
 * @brief Returns the directional selection by index.
 * @param d A non-null, borrowed document on its UI thread.
 * @param index Index from zero.
 * @return Copy selection, zero selection on error.
 */
tkui_code_selection tkui_code_document_selection(const tkui_code_document *d, size_t index);
/**
 * @brief Sets selections by combining intersecting ranges and matching carts.
 * @param d A non-null, borrowed document on its UI thread.
 * @param selections Borrowing a non-empty array of positions on the boundaries of the graph.
 * @param count The number of elements.
 * @return OK, ARGUMENT or MEMORY, the previous state is retained in case of error.
 */
tkui_status tkui_code_document_set_selections(tkui_code_document *d,
                                              const tkui_code_selection *selections,
                                              size_t count);
/**
 * @brief Selects a rectangle across all affected rows.
 * @param d A non-null, borrowed document on its UI thread.
 * @param line1 Anchor row number from zero.
 * @param col1 Anchor column from zero with tab width.
 * @param line2 The row number of the cart from zero.
 * @param col2 The column of the cart from zero with tab width.
 * @return OK, ARGUMENT or MEMORY; short lines are limited to the end of the text.
 */
tkui_status tkui_code_document_rectangle(
    tkui_code_document *d, size_t line1, size_t col1, size_t line2, size_t col2);
/**
 * @brief Configure tabs, indent shifts, and pair input.
 * @param d A non-null, borrowed document on its UI thread.
 * @param width Tab width in columns 1 to 32, default 4.
 * @param spaces A non-zero value selects spaces, enabled by default.
 * @param indent A non-zero value moves the indent on Enter, enabled by default.
 * @param pairs A non-zero value enables autoclosing of brackets and quotation marks, enabled by
 *     default.
 * @return OK or ARGUMENT.
 */
tkui_status tkui_code_document_configure(
    tkui_code_document *d, unsigned width, int spaces, int indent, int pairs);
/**
 * @brief Returns the width of the tab for rendering.
 * @param d A non-null, borrowed document on its UI thread.
 * @return Tab width in columns, 4 for NULL.
 */
unsigned tkui_code_document_tab_width(const tkui_code_document *d);
/**
 * @brief Changes the indentation policy, preserving auto-indentation and auto-pair.
 * @param d A non-null, borrowed document on its UI thread.
 * @param width Tab width in columns, 1 to 32.
 * @param spaces A non-zero value selects spaces, zero selects TAB characters.
 * @return OK or ARGUMENT; text, selections and undo history are preserved.
 */
tkui_status tkui_code_document_set_indentation(tkui_code_document *d, unsigned width, int spaces);
/**
 * @brief Reads the indentation policy.
 * @param d Borrowing document, let's say NULL.
 * @return 1 for spaces or NULL, 0 for TAB characters.
 */
int tkui_code_document_indents_with_spaces(const tkui_code_document *d);
/**
 * @brief Apply insertion to all allocations in a single transaction.
 * @param d A non-null, borrowed document on its UI thread.
 * @param text Borrowing UTF-8 string with a terminating NUL, not NULL.
 * @param typing A non-zero value includes autopair and continuous input grouping.
 * @return OK, ARGUMENT or MEMORY, including atomic failure.
 */
tkui_status tkui_code_document_insert(tkui_code_document *d, const char *text, int typing);

/**
 * @brief Inserts text, replacing the grapheme to the right of the empty carts with one transaction.
 * @param d A non-null, borrowed document on its UI thread.
 * @param text Strict UTF-8 with a terminating NUL, not NULL; no buffer is saved. An empty
 *     string does not change anything. CR or LF converts all input to normal insertion.
 * @return OK, ARGUMENT or MEMORY; in case of error, text, selections and history are saved.
 * @note Non-empty selections are replaced entirely. Empty carts are replaced before EOL or the
 *     next selection; the rest of the text is inserted. Autopairs are not applied.
 */
tkui_status tkui_code_document_overwrite(tkui_code_document *d, const char *text);

/**
 * @brief Inserts the text of the single-transaction swap.
 * @param d A non-null, borrowed document on its UI thread.
 * @param text Borrowing strict UTF-8 with a terminating NUL, not NULL.
 * @param spread A non-zero value spreads individual lines across multiple selections in the
 *     document order if the number of lines is the same. A single ending LF or CRLF does not
 *     form an empty line; internal empty lines are involved. Otherwise, all text is inserted.
 * @return OK, ARGUMENT or MEMORY; in case of error, text, selections and history are saved.
 */
tkui_status tkui_code_document_paste(tkui_code_document *d, const char *text, int spread);
/**
 * @brief Replaces the range with one transaction, moving the cart to the end of the insertion.
 * @param d A non-null, borrowed document on its UI thread.
 * @param first Including initial byte offset.
 * @param last The finite byte offset is exclusive.
 * @param text Borrowing UTF-8 string with a terminating NUL, not NULL.
 * @return OK, ARGUMENT for incorrect borders/UTF-8 or MEMORY.
 */
tkui_status tkui_code_document_replace(tkui_code_document *d,
                                       size_t first,
                                       size_t last,
                                       const char *text);
/**
 * @brief Execute an editor command on the current document selections.
 * @param d Non-null document borrowed on its UI thread.
 * @param command A tkui_code_command. The command contracts are described below.
 * @param extend For navigation, a nonzero value preserves selection anchors. Deletion and
 *     the editing and selection commands described below ignore this flag.
 * @return OK on success, ARGUMENT for an invalid argument, MEMORY on allocation failure, or
 *     UNSUPPORTED when a required comment delimiter is unavailable. An empty history allows
 *     undo or redo to succeed without changes.
 *
 * WORD_PART_* augments Unicode word navigation with ASCII subword boundaries such as camelCase
 * and HTTPServer. Moving right stops before a run of underscores or hyphens, moving left after
 * it. DELETE_WORD_PART_* deletes a selection exactly or extends an empty caret to that boundary.
 * Graphemes and CRLF remain indivisible. Multiple deletions form one undo step. Block commenting
 * preserves the selected content and its direction. At an empty caret it inserts paired
 * delimiters and places the caret between them.
 *
 * DELETE_TO_LINE_START and DELETE_TO_LINE_END delete a nonempty selection exactly. From an
 * empty caret they delete to the logical line boundary. At that boundary they delete one adjacent
 * LF or CRLF, and at the edge of the document they do nothing. DELETE_WORD_* uses WORD_LEFT or
 * WORD_RIGHT boundaries, including spaces, when the selection is empty. DELETE_LINES excludes
 * a final line if the selection ends at its start. Deleting the last line removes its preceding
 * line break. Adjacent or overlapping deletions merge. Carets move to the starts of the deleted
 * ranges. All deletions form one undo step. Failure preserves state, and an empty deletion
 * preserves history and revisions.
 *
 * SELECT_NEXT_OCCURRENCE first expands empty carets to Unicode word segments. Otherwise it adds
 * the next literal occurrence of the first selection, wrapping at end of file.
 * SELECT_PREVIOUS_OCCURRENCE and MOVE_SELECTION_TO_PREVIOUS_OCCURRENCE search backwards, wrap at
 * the start and skip occupied ranges. SELECT_ALL_OCCURRENCES selects all nonoverlapping matches
 * of the first selection or, if empty, the segment at the first caret. Search is case-sensitive
 * and literal, without whole-word filtering. Matches must start and end on grapheme boundaries.
 * Selections follow document order and inherit the first selection's direction. Text, undo/redo
 * and text revision stay intact. Allocation failure also preserves selections.
 *
 * SELECT_LINES selects the touched lines forward through their line endings. Repeating on a fully
 * selected line adds the next line. INSERT_LINE_* uses each caret's line and ignores its anchor.
 * Carets on the same line create one insertion. The command preserves local LF/CRLF, copies
 * leading indentation when auto-indent is enabled and puts the caret after the indentation.
 * Existing text is preserved and all insertions form one undo step.
 *
 * JOIN_LINES joins touched lines, including the next line when only one is selected. A selection
 * ending at the start of a line excludes it. Spaces and tabs at each join are removed, leaving
 * one ASCII space between nonempty parts. Other bytes are preserved. Selections retain direction
 * as they are mapped through replacements, and all joins form one undo step. Joining the last
 * line alone makes no change. CURSORS_AT_LINE_ENDS places one caret before each touched EOL,
 * excluding a line at the right boundary. An empty selection gets a caret at its own line end.
 * Text, undo/redo and text revision stay intact.
 *
 * MOVE_LINES_* and COPY_LINES_* act on whole lines. Adjacent blocks merge, and a selection ending
 * at the start of a line excludes it. Selection direction and byte columns are retained. COPY
 * selects the new copies. MOVE at a document edge makes no change. Swapping the last line shifts
 * the EOL between neighbors and preserves the absence of a final newline. Copying a final block
 * without an EOL inserts a local LF or CRLF between the copies. Each command forms one undo step.
 *
 * TRIM_TRAILING_WHITESPACE removes ASCII spaces and tabs before LF, CRLF and end of file
 * throughout the document. Selection direction is preserved. Positions inside a removed suffix
 * move to the new line end. Other bytes and line endings are preserved. If there is nothing to
 * trim, selections, history and both revisions stay intact.
 *
 * SORT_LINES_* sorts multiline selections, excluding a line at the right boundary. Overlapping
 * blocks merge and adjacent blocks sort independently. Comparison uses case-sensitive Unicode
 * code-point order without locale or numeric interpretation. Each position retains its LF or
 * CRLF. Changed blocks are selected in full, excluding the last EOL, with their direction
 * preserved. Other positions retain byte offsets rounded right to a grapheme boundary. One sort
 * forms one undo step. Sorted blocks, single lines and empty carets preserve state and redo.
 * REVERSE_LINES reverses line contents within the same blocks under the same EOL, selection,
 * undo and no-change rules.
 *
 * DELETE_DUPLICATE_LINES keeps the first byte-identical line in each such block, preserving its
 * order, separator and the block's final EOL. Case and whitespace matter, and no Unicode
 * normalization is applied. Changed blocks are selected in their original direction. Other
 * positions shift by the number of bytes removed. A block without duplicates preserves state,
 * history and both revisions.
 *
 * INDENTATION_TO_SPACES and INDENTATION_TO_TABS convert leading ASCII spaces and tabs throughout
 * the document using the configured tab width. They preserve visual indentation, line contents
 * and EOL. Tabs may be followed by the remaining spaces. A space with a combining mark remains
 * one grapheme. Positions map by visual column, rounding left inside a new tab. Coincident carets
 * merge. One undo restores the previous selections. The spaces-on-input setting is unchanged.
 * Already canonical indentation preserves revisions, history and redo.
 *
 * EOL_TO_LF and EOL_TO_CRLF convert existing LF and CRLF throughout the document, preserving
 * isolated CR and the presence or absence of a final newline. Logical positions and selection
 * directions are retained. Conversion forms one undo step and allocation failure preserves the
 * document. If existing endings already match, the command allocates nothing and preserves
 * revisions and redo. If a preserved CR and a new LF form a pair, a position between them rounds
 * right to the grapheme boundary. Later commands treat the pair as CRLF.
 *
 * ADD_CURSOR_ABOVE and ADD_CURSOR_BELOW preserve selections and add an empty caret one logical
 * line beyond the outermost caret in the requested direction. Repeating preserves the target
 * visual column across short lines, honoring tab width and grapheme boundaries. A caret outside
 * the document is skipped. Text and undo/redo are preserved. Scrolling targets the new caret.
 *
 * TRANSPOSE_CHARACTERS swaps the graphemes around an empty caret, or the last two graphemes at
 * line end. It skips nonempty selections, line starts and lines shorter than two graphemes.
 * Line endings are preserved. Overlapping pairs are visited left to right and an already touched
 * pair is skipped. The caret moves after the pair. All swaps form one undo step.
 *
 * REMOVE_SECONDARY_CURSORS retains selection 0 with its direction. It allocates nothing and
 * preserves text and undo/redo. A single selection remains unchanged.
 */
tkui_status tkui_code_document_command(tkui_code_document *d,
                                       tkui_code_command command,
                                       int extend);

#ifdef __cplusplus
}
#endif
#endif
