/** @file tkui_code_document_rope.c @brief Indexed shared buffers and persistent AVL tree. */
#include "tkui_code_document_rope_internal.h"
#include "tkui_grapheme.h"
#include "tkui_unicode_internal.h"
#include <string.h>

/**
 * @brief Reads the number of bytes, graphs or LFs in the subtree.
 * @param root Borrowing root or NULL for empty text.
 * @param axis The coordinate from code_axis.
 * @return Weight, zero for an empty tree.
 */
size_t tkui_code_rope_weight(const code_rope *root, enum code_axis axis)
{
    return root ? root->count[axis] : 0;
}

/**
 * @brief Divides ownership by an unchangeable root.
 * @param root Borrowing root or NULL for empty text.
 * @return The new owner reference is either NULL.
 */
code_rope *tkui_code_rope_retain(code_rope *root)
{
    if (root)
    {
        ++root->refs;
    }
    return root;
}

/**
 * @brief Releases the last reference to the buffer and its indexes.
 * @param blob The reference to be passed is either NULL.
 * @return Returns nothing, decreases the link count.
 */
static void blob_release(code_blob *blob)
{
    if (blob && !--blob->refs)
    {
        tkui_free(blob->boundaries);
        tkui_free(blob->breaks);
        tkui_free(blob->tabs);
        tkui_free(blob->text);
        tkui_free(blob);
    }
}

/**
 * @brief Releases a reference to the version of the tree.
 * @param root The owner reference is either NULL.
 * @return It does not return anything, it releases the inaccessible fragments.
 */
void tkui_code_rope_release(code_rope *root)
{
    if (root && !--root->refs)
    {
        tkui_code_rope_release(root->left);
        tkui_code_rope_release(root->right);
        blob_release(root->blob);
        tkui_free(root);
    }
}

/**
 * @brief Counts boundaries that end in or before a position.
 * @param offsets Sorted ends, NULL allowed at count=0.
 * @param count The number of elements.
 * @param offset Byte offset from the beginning of the document.
 * @return The number of endings is no more than offset.
 */
static size_t upper_bound(const size_t *offsets, size_t count, size_t offset)
{
    size_t low = 0;
    while (low < count)
    {
        size_t mid = low + (count - low) / 2;
        if (offsets[mid] <= offset)
        {
            low = mid + 1;
        }
        else
        {
            count = mid;
        }
    }
    return low;
}

/**
 * @brief Returns the index of ends in the corresponding coordinate system.
 * @param blob Borrowed indexed buffer, not NULL.
 * @param axis CODE_GRAPHEMES, CODE_BREAKS or CODE_TABS.
 * @return Borrowed array, NULL is allowed for empty index.
 */
static const size_t *blob_ends(const code_blob *blob, enum code_axis axis)
{
    if (axis == CODE_TABS)
    {
        return blob->tabs;
    }
    return axis == CODE_BREAKS ? blob->breaks : blob->boundaries + 1;
}

/**
 * @brief Counts positions from the full Unicode index or the thin ASCII/CRLF map.
 * @param blob Borrowed indexed buffer, not NULL.
 * @param axis Coordinate graph, string or tab.
 * @param offset The position within the buffer in bytes.
 * @return The rank of the specified item.
 */
static size_t blob_rank(const code_blob *blob, enum code_axis axis, size_t offset)
{
    if (axis == CODE_GRAPHEMES && blob->ascii)
    {
        size_t pairs = blob->count[CODE_BYTES] - blob->count[CODE_GRAPHEMES];
        return offset - upper_bound(blob->boundaries, pairs, offset);
    }
    return upper_bound(blob_ends(blob, axis), blob->count[axis], offset);
}

/**
 * @brief Converts a non-zero rank to an internal byte offset.
 * @param blob Borrowed indexed buffer, not NULL.
 * @param axis Coordinate graph, string or tab.
 * @param index Nonzero rank is not greater than the buffer weight.
 * @return The byte position of the end of the selected unit.
 */
static size_t blob_select(const code_blob *blob, enum code_axis axis, size_t index)
{
    if (axis == CODE_GRAPHEMES && blob->ascii)
    {
        size_t lo = 0, hi = blob->count[CODE_BYTES] - blob->count[CODE_GRAPHEMES];
        while (lo < hi)
        {
            size_t mid = lo + (hi - lo) / 2;
            if (blob->boundaries[mid] - mid <= index)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
        return index + lo;
    }
    return blob_ends(blob, axis)[index - 1];
}

/**
 * @brief Creates a sheet separating the bytes and both search indexes.
 * @param blob Borrowed indexed buffer, not NULL.
 * @param first Including initial byte offset.
 * @param last The finite byte offset is exclusive.
 * @param ok Mandatory success flag; dropped on memory failure.
 * @return The owner node or NULL on failure.
 */
static code_rope *leaf(code_blob *blob, size_t first, size_t last, int *ok)
{
    enum code_axis axis;
    code_rope *node = tkui_alloc(sizeof(*node));
    if (!node)
    {
        *ok = 0;
        return NULL;
    }
    node->refs = 1;
    node->height = 1;
    node->blob = blob;
    ++blob->refs;
    node->base[CODE_BYTES] = first;
    node->count[CODE_BYTES] = last - first;
    for (axis = CODE_GRAPHEMES; axis <= CODE_TABS; ++axis)
    {
        node->base[axis] = blob_rank(blob, axis, first);
        node->count[axis] = blob_rank(blob, axis, last) - node->base[axis];
    }
    return node;
}

/**
 * @brief Builds the new UTF-8 buffer index once when loaded or modified.
 * @param text Borrowing length bytes UTF-8, not NULL, terminating NUL is not required.
 * @param length The size of the borrowed text range in bytes.
 * @param status A mandatory output of the error cause.
 * @return The owner root is either NULL on empty or failed.
 */
code_rope *tkui_code_rope_build(const char *text, size_t length, tkui_status *status)
{
    code_blob *blob;
    code_rope *root = NULL;
    size_t maps, entries, i, n = 0, tabs = 0, pairs = 0;
    int ok = 1, ascii = 1;
    *status = TKUI_OK;
    if (!length)
    {
        return NULL;
    }
    for (i = 0; i < length; ++i)
    {
        if ((unsigned char)text[i] >= 128)
        {
            ascii = 0;
        }
        if (text[i] == '\t')
        {
            ++tabs;
        }
        if (text[i] == '\n')
        {
            ++n;
            if (i && text[i - 1] == '\r')
            {
                ++pairs;
            }
        }
    }
    /* In ordinary ASCII, the file stores only LF positions and CRLF exceptions. */
    maps = ascii ? length - pairs + 1 : tkui_grapheme_boundaries(text, length, NULL, 0);
    entries = ascii ? pairs : maps;
    if (!maps || entries > SIZE_MAX / sizeof(size_t) || tabs > SIZE_MAX / sizeof(size_t) ||
        n > SIZE_MAX / sizeof(size_t))
    {
        *status = TKUI_ERROR_ARGUMENT;
        return NULL;
    }
    blob = tkui_alloc(sizeof(*blob));
    if (!blob)
    {
        *status = TKUI_ERROR_MEMORY;
        return NULL;
    }
    blob->refs = 1;
    blob->ascii = ascii;
    if (entries)
    {
        blob->boundaries = tkui_alloc(entries * sizeof(size_t));
    }
    if (tabs)
    {
        blob->tabs = tkui_alloc(tabs * sizeof(size_t));
    }
    blob->text = tkui_alloc(length);
    if (n)
    {
        blob->breaks = tkui_alloc(n * sizeof(size_t));
    }
    if (!blob->text || (entries && !blob->boundaries) || (n && !blob->breaks) ||
        (tabs && !blob->tabs))
    {
        *status = TKUI_ERROR_MEMORY;
    }
    else
    {
        memcpy(blob->text, text, length);
        blob->count[CODE_BYTES] = length;
        blob->count[CODE_GRAPHEMES] = maps - 1;
        blob->count[CODE_BREAKS] = n;
        blob->count[CODE_TABS] = tabs;
        if (!ascii)
        {
            tkui_grapheme_boundaries(text, length, blob->boundaries, maps);
        }
        n = 0;
        tabs = 0;
        pairs = 0;
        for (i = 0; i < length; ++i)
        {
            if (text[i] == '\n')
            {
                blob->breaks[n++] = i + 1;
                if (ascii && i && text[i - 1] == '\r')
                {
                    blob->boundaries[pairs++] = i;
                }
            }
            if (text[i] == '\t')
            {
                blob->tabs[tabs++] = i + 1;
            }
        }
        root = leaf(blob, 0, length, &ok);
        if (!ok)
        {
            *status = TKUI_ERROR_MEMORY;
        }
    }
    blob_release(blob);
    return root;
}

/**
 * @brief Builds an inner vertex while retaining ownership of the entry trees.
 * @param a The borrowed left tree is either NULL.
 * @param b The borrowed right tree is either NULL.
 * @param ok Mandatory success flag; dropped on memory failure.
 * @return The owner result is either NULL on failure or an empty result.
 */
static code_rope *branch(code_rope *a, code_rope *b, int *ok)
{
    code_rope *node;
    int axis;
    if (!*ok)
    {
        return NULL;
    }
    if (!a || !b)
    {
        return tkui_code_rope_retain(a ? a : b);
    }
    node = tkui_alloc(sizeof(*node));
    if (!node)
    {
        *ok = 0;
        return NULL;
    }
    node->refs = 1;
    node->height = 1 + (a->height > b->height ? a->height : b->height);
    node->left = tkui_code_rope_retain(a);
    node->right = tkui_code_rope_retain(b);
    for (axis = CODE_BYTES; axis <= CODE_TABS; ++axis)
    {
        node->count[axis] = a->count[axis] + b->count[axis];
    }
    return node;
}

/**
 * @brief Restores the AVL invariant after one subtree grows by a maximum of one.
 * @param a The borrowed left tree is either NULL.
 * @param b The borrowed right tree is either NULL.
 * @param ok Mandatory success flag; dropped on memory failure.
 * @return Balanced owner reference or NULL.
 */
static code_rope *balance(code_rope *a, code_rope *b, int *ok)
{
    code_rope *left = NULL, *right = NULL, *result;
    if (!*ok || !a || !b)
    {
        return branch(a, b, ok);
    }
    if (a->height > b->height + 1)
    {
        if (a->left->height >= a->right->height)
        {
            left = tkui_code_rope_retain(a->left);
            right = branch(a->right, b, ok);
        }
        else
        {
            left = branch(a->left, a->right->left, ok);
            right = branch(a->right->right, b, ok);
        }
    }
    else if (b->height > a->height + 1)
    {
        if (b->right->height >= b->left->height)
        {
            left = branch(a, b->left, ok);
            right = tkui_code_rope_retain(b->right);
        }
        else
        {
            left = branch(a, b->left->left, ok);
            right = branch(b->left->right, b->right, ok);
        }
    }
    else
    {
        return branch(a, b, ok);
    }
    result = branch(left, right, ok);
    tkui_code_rope_release(left);
    tkui_code_rope_release(right);
    return result;
}

/**
 * @brief Connects two trees with copying only along the AVL path.
 * @param a The borrowed left tree is either NULL.
 * @param b The borrowed right tree is either NULL.
 * @param ok Mandatory success flag; dropped on memory failure.
 * @return The new owner root is either NULL.
 */
static code_rope *join(code_rope *a, code_rope *b, int *ok)
{
    code_rope *mid, *result;
    if (!*ok || !a || !b)
    {
        return branch(a, b, ok);
    }
    if (a->height > b->height + 1)
    {
        mid = join(a->right, b, ok);
        result = balance(a->left, mid, ok);
    }
    else if (b->height > a->height + 1)
    {
        mid = join(a, b->left, ok);
        result = balance(mid, b->right, ok);
    }
    else
    {
        return branch(a, b, ok);
    }
    tkui_code_rope_release(mid);
    return result;
}

/**
 * @brief Extracts a subtree of the range on known boundaries of the graph.
 * @param root Borrowing root or NULL for empty text.
 * @param first Including initial byte offset.
 * @param last The finite byte offset is exclusive.
 * @param ok Mandatory success flag; dropped on memory failure.
 * @return Owner tree, NULL for empty space or failure.
 */
static code_rope *slice(code_rope *root, size_t first, size_t last, int *ok)
{
    size_t middle;
    code_rope *left, *right, *result;
    if (!*ok || first == last || !root)
    {
        return NULL;
    }
    if (!first && last == root->count[CODE_BYTES])
    {
        return tkui_code_rope_retain(root);
    }
    if (root->blob)
    {
        return leaf(root->blob, root->base[CODE_BYTES] + first, root->base[CODE_BYTES] + last, ok);
    }
    middle = root->left->count[CODE_BYTES];
    if (last <= middle)
    {
        return slice(root->left, first, last, ok);
    }
    if (first >= middle)
    {
        return slice(root->right, first - middle, last - middle, ok);
    }
    left = slice(root->left, first, middle, ok);
    right = slice(root->right, 0, last - middle, ok);
    result = join(left, right, ok);
    tkui_code_rope_release(left);
    tkui_code_rope_release(right);
    return result;
}

/**
 * @brief Looks for ranks by total weights of branches and index of a single leaf.
 * @param root Borrowing root or NULL for empty text.
 * @param offset Byte offset from the beginning of the document.
 * @param axis CODE_GRAPHEMES, CODE_BREAKS or CODE_TABS.
 * @return The number of borders up to and including offset.
 */
size_t tkui_code_rope_rank(const code_rope *root, size_t offset, enum code_axis axis)
{
    size_t skipped = 0;
    if (!root || offset >= root->count[CODE_BYTES])
    {
        return tkui_code_rope_weight(root, axis);
    }
    while (!root->blob)
    {
        if (offset < root->left->count[CODE_BYTES])
        {
            root = root->left;
        }
        else
        {
            offset -= root->left->count[CODE_BYTES];
            skipped += root->left->count[axis];
            root = root->right;
        }
    }
    return skipped +
           (blob_rank(root->blob, axis, root->base[CODE_BYTES] + offset) - root->base[axis]);
}

/**
 * @brief Finds the byte end of a grapheme or translation of a string with a given sequence number.
 * @param root Borrowing root or NULL for empty text.
 * @param index Index from zero.
 * @param axis CODE_GRAPHEMES, CODE_BREAKS or CODE_TABS.
 * @return Byte offset limited by length.
 */
size_t tkui_code_rope_select(const code_rope *root, size_t index, enum code_axis axis)
{
    size_t skipped = 0;
    if (!root || !index)
    {
        return 0;
    }
    if (index > root->count[axis])
    {
        return root->count[CODE_BYTES];
    }
    while (!root->blob)
    {
        if (index <= root->left->count[axis])
        {
            root = root->left;
        }
        else
        {
            index -= root->left->count[axis];
            skipped += root->left->count[CODE_BYTES];
            root = root->right;
        }
    }
    return skipped +
           (blob_select(root->blob, axis, root->base[axis] + index) - root->base[CODE_BYTES]);
}

/**
 * @brief Copying with invisible subtrees skipped.
 * @param root Borrowing root or NULL for empty text.
 * @param offset Byte offset from the beginning of the document.
 * @param out Output area with capacity or NULL if capacity=0.
 * @param capacity The number of bytes requested.
 * @return The number of bytes written.
 */
size_t tkui_code_rope_read(const code_rope *root, size_t offset, char *out, size_t capacity)
{
    size_t n;
    if (!root || !capacity || !out || offset >= root->count[CODE_BYTES])
    {
        return 0;
    }
    n = root->count[CODE_BYTES] - offset;
    if (capacity > n)
    {
        capacity = n;
    }
    if (root->blob)
    {
        memcpy(out, root->blob->text + root->base[CODE_BYTES] + offset, capacity);
        return capacity;
    }
    if (offset >= root->left->count[CODE_BYTES])
    {
        return tkui_code_rope_read(
            root->right, offset - root->left->count[CODE_BYTES], out, capacity);
    }
    n = tkui_code_rope_read(root->left, offset, out, capacity);
    return n + tkui_code_rope_read(root->right, 0, out + n, capacity - n);
}

/**
 * @brief Extracts a byte for neighbor analysis at the intersection of fragments.
 * @param root Borrowing root or NULL for empty text.
 * @param offset Byte offset from the beginning of the document.
 * @return Signless byte value or 0 at the end of the text.
 */
unsigned tkui_code_rope_byte(const code_rope *root, size_t offset)
{
    char value = 0;
    tkui_code_rope_read(root, offset, &value, 1);
    return (unsigned char)value;
}

/**
 * @brief Determines junctions where concatenation can change the segmentation of UAX #29.
 * @param before The last byte of the left part, zero if it is not.
 * @param after The first byte of the right part, zero if it is not.
 * @return 1. If necessary, check the adjacent grapheme.
 */
static int contextual(unsigned before, unsigned after)
{
    return before && after && (before >= 128 || after >= 128 || (before == '\r' && after == '\n'));
}

/**
 * @brief Finds the reference scalar to restore segmentation at the junction.
 * @param root The borrowed document tree can be NULL.
 * @param offset Byte position of the beginning of the grapheme.
 * @return 1, if after this scalar the old and new contexts will necessarily coincide.
 */
static int resets_context(const code_rope *root, size_t offset)
{
    unsigned char bytes[4];
    uint32_t scalar;
    size_t length = tkui_code_rope_read(root, offset, (char *)bytes, sizeof(bytes));
    return tkui_utf8_decode_scalar(bytes, length, &scalar) && tkui_grapheme_resets_context(scalar);
}

/**
 * @brief Reassembles only the region whose grapheme depends on the changed neighbors.
 * @param root Borrowing root or NULL for empty text.
 * @param first Including initial byte offset.
 * @param last The finite byte offset is exclusive.
 * @param text Borrowing length bytes UTF-8, not NULL, terminating NUL is not required.
 * @param length The number of bytes in the insert.
 * @param status Mandatory exit of the operation status.
 * @return The owner version of the tree, NULL for empty text or errors.
 */
code_rope *tkui_code_rope_splice(code_rope *root,
                                 size_t first,
                                 size_t last,
                                 const char *text,
                                 size_t length,
                                 tkui_status *status)
{
    size_t total = tkui_code_rope_weight(root, CODE_BYTES), start = first, end = last;
    unsigned before = first ? tkui_code_rope_byte(root, first - 1) : 0;
    unsigned after = tkui_code_rope_byte(root, last);
    char *buffer = NULL;
    size_t inserted;
    code_rope *middle, *left, *right, *prefix, *result;
    int ok = 1;
    if (length >= SIZE_MAX - (total - (last - first)))
    {
        *status = TKUI_ERROR_MEMORY;
        return NULL;
    }

    /* The ZWJ, InCB, and Extend chains are in the previous grapheme. Within the transaction, a
       neighboring substitution could have moved the grapheme boundary beyond our byte range. */
    start = tkui_code_rope_select(
        root, tkui_code_rope_rank(root, first, CODE_GRAPHEMES), CODE_GRAPHEMES);
    if (start == first && first && contextual(before, length ? (unsigned char)text[0] : after))
    {
        start = tkui_code_rope_select(
            root, tkui_code_rope_rank(root, first, CODE_GRAPHEMES) - 1, CODE_GRAPHEMES);
    }
    if (start < first)
    {
        size_t rank = tkui_code_rope_rank(root, start, CODE_GRAPHEMES);
        while (rank && !resets_context(root, start))
        {
            start = tkui_code_rope_select(root, --rank, CODE_GRAPHEMES);
        }
    }
    if (end < total)
    {
        size_t rank = tkui_code_rope_rank(root, end, CODE_GRAPHEMES);
        if (tkui_code_rope_select(root, rank, CODE_GRAPHEMES) != end ||
            contextual(length ? (unsigned char)text[length - 1] : before, after))
        {
            /* Continue through dependent grapheme, e.g. flags or InCB Extend, until the same scalar
               synchronizes the old and new states. */
            while (end < total)
            {
                int stable = resets_context(root, end);
                end = tkui_code_rope_select(root, ++rank, CODE_GRAPHEMES);
                if (stable)
                {
                    break;
                }
            }
        }
    }
    inserted = first - start + length + (end - last);
    if (inserted != length)
    {
        buffer = tkui_alloc(inserted);
        if (!buffer)
        {
            *status = TKUI_ERROR_MEMORY;
            return NULL;
        }
        tkui_code_rope_read(root, start, buffer, first - start);
        memcpy(buffer + (first - start), text, length);
        tkui_code_rope_read(root, last, buffer + (first - start) + length, end - last);
        text = buffer;
    }
    middle = tkui_code_rope_build(text, inserted, status);
    tkui_free(buffer);
    if (*status != TKUI_OK)
    {
        return NULL;
    }
    left = slice(root, 0, start, &ok);
    right = slice(root, end, total, &ok);
    prefix = join(left, middle, &ok);
    result = join(prefix, right, &ok);
    tkui_code_rope_release(left);
    tkui_code_rope_release(middle);
    tkui_code_rope_release(right);
    tkui_code_rope_release(prefix);
    if (!ok)
    {
        *status = TKUI_ERROR_MEMORY;
    }
    return result;
}
