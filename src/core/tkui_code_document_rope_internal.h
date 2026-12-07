/** @file tkui_code_document_rope_internal.h @brief Persistent AVL tree of UTF-8 fragments. */
#ifndef TACTIK_CODE_DOCUMENT_ROPE_H
#define TACTIK_CODE_DOCUMENT_ROPE_H
#include "tactik/tkui_code_document.h"

/** @brief The weight of the subtree for addressing by bytes, grapheme, or string translations. */
enum code_axis
{
    CODE_BYTES,
    CODE_GRAPHEMES,
    CODE_BREAKS,
    CODE_TABS
};

/** @brief Buffer and maps of the displacements of the boundaries of the graph and the positions immediately after LF. */
typedef struct code_blob
{
    size_t refs;
    size_t *boundaries;
    size_t *breaks;
    size_t *tabs;
    size_t count[4];
    int ascii;
    char *text;
} code_blob;

/** @brief The sheet refers to a buffer range, the branch has two non-empty children. */
typedef struct code_rope
{
    struct code_rope *left, *right;
    code_blob *blob;
    size_t refs, count[4], base[4];
    unsigned height;
} code_rope;

/**
 * @brief Returns the weight of the tree at the selected coordinate.
 * @param root Borrowing root or NULL for empty text.
 * @param axis The unit of measurement code_axis.
 * @return Weight, for an empty tree, is zero.
 */
size_t tkui_code_rope_weight(const code_rope *root, enum code_axis axis);
/**
 * @brief Gets an additional reference to the unchangeable root.
 * @param root Borrowing root or NULL for empty text.
 * @return The root is shared, NULL for an empty tree.
 */
code_rope *tkui_code_rope_retain(code_rope *root);
/**
 * @brief Releases a possessing tree reference.
 * @param root The reference to be passed is either NULL.
 * @return Returns nothing, frees unreachable nodes and buffers.
 */
void tkui_code_rope_release(code_rope *root);
/**
 * @brief Indexes text in a single source buffer.
 * @param text Borrowing length bytes UTF-8, not NULL, terminating NUL is not required.
 * @param length Length in bytes, terminating NUL is not required.
 * @param status Required output is OK, ARGUMENT or MEMORY.
 * @return The owner root is either NULL in case of error or empty text.
 */
code_rope *tkui_code_rope_build(const char *text, size_t length, tkui_status *status);
/**
 * @brief Finds the number of completed graphs or translations of a string to a position.
 * @param root Borrowing root or NULL for empty text.
 * @param offset Byte offset from the beginning of the document.
 * @param axis CODE_GRAPHEMES, CODE_BREAKS or CODE_TABS.
 * @return Rank from zero, inside the grapheme is rounded down.
 */
size_t tkui_code_rope_rank(const code_rope *root, size_t offset, enum code_axis axis);
/**
 * @brief Looks for a byte position by rank.
 * @param root Borrowing root or NULL for empty text.
 * @param index Index from zero.
 * @param axis CODE_GRAPHEMES, CODE_BREAKS or CODE_TABS.
 * @return Bytes up to the specified limit, if exceeds the length returns end.
 */
size_t tkui_code_rope_select(const code_rope *root, size_t index, enum code_axis axis);
/**
 * @brief Reads a range of several leaves into the caller code buffer.
 * @param root Borrowing root or NULL for empty text.
 * @param offset Byte offset from the beginning of the document.
 * @param out A required buffer size of at least capacity byte.
 * @param capacity Capacity in bytes.
 * @return The actual number of bytes.
 */
size_t tkui_code_rope_read(const code_rope *root, size_t offset, char *out, size_t capacity);
/**
 * @brief Reads one byte or zero limiter after the end.
 * @param root Borrowing root or NULL for empty text.
 * @param offset Byte offset from the beginning of the document.
 * @return The value of the byte, 0 at the end.
 */
unsigned tkui_code_rope_byte(const code_rope *root, size_t offset);
/**
 * @brief Cuts the range and pastes new text, restoring grapheme at junctions.
 * @param root Borrowing root or NULL for empty text.
 * @param first Including initial byte offset.
 * @param last The finite byte offset is exclusive.
 * @param text Borrowing length bytes UTF-8, not NULL, terminating NUL is not required.
 * @param length The insertion length in non-zero UTF-8 bytes.
 * @param status Required output is OK, MEMORY or ARGUMENT.
 * @return The new owner root or NULL for an empty result or error.
 */
code_rope *tkui_code_rope_splice(code_rope *root,
                                 size_t first,
                                 size_t last,
                                 const char *text,
                                 size_t length,
                                 tkui_status *status);
#endif
