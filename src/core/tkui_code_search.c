/** @file tkui_code_search.c @brief UTF-8 search by Thompson automaton without recursive bounce. */
#include "tactik/tkui_code_syntax.h"
#include "tactik/tkui_unicode.h"
#include "tkui_case_fold_internal.h"
#include "tkui_unicode_internal.h"
#include "tkui_word.h"
#include <stdlib.h>
#include <string.h>

/** @brief The type of instruction of the finite automaton. */
typedef enum operation
{
    OP_CHAR,
    OP_ANY,
    OP_CLASS,
    OP_BEGIN,
    OP_END,
    OP_JUMP,
    OP_BRANCH,
    OP_MATCH
} operation;

typedef struct instruction
{
    operation op;
    size_t next, branch;
    uint32_t scalar;
    size_t ranges, count;
    int negative;
} instruction;

typedef struct char_range
{
    uint32_t first, last;
} char_range;

/** @brief Unfilled transitions are linked through the fields of the unlinked fragment. */
typedef struct fragment
{
    size_t start, first, last;
} fragment;

typedef struct program
{
    instruction *code;
    size_t used, capacity, entry;
    char_range *ranges;
    size_t range_count, range_capacity;
    const unsigned char *p;
    size_t left;
    unsigned flags;
    int failed;
} program;

typedef struct active_state
{
    size_t index, origin;
} active_state;

typedef struct state_set
{
    active_state *items;
    unsigned char *seen;
    size_t count;
} state_set;

typedef struct matcher
{
    program re;
    state_set a, b;
    size_t *stack;
    char *text;
    unsigned char *word_edges;
    size_t length;
} matcher;

/**
 * @brief Reserves the statement and its list of outgoing transitions.
 * @param re Pre-assigned program.
 * @param op The operation of the statement being created.
 * @return Fragment with one output; error sets re->failed.
 */
static fragment emit(program *re, operation op)
{
    fragment out = { 0, 0, 0 };
    instruction *node;
    if (re->used >= re->capacity)
    {
        re->failed = 1;
        return out;
    }
    out.start = re->used++;
    out.first = out.last = out.start * 2;
    node = &re->code[out.start];
    node->op = op;
    node->next = node->branch = SIZE_MAX;
    return out;
}

/**
 * @brief Addresses the empty transition by instruction and branch index.
 * @param re Live program.
 * @param slot The double instruction index plus 0 or 1.
 * @return The borrowed address of a single transition field.
 */
static size_t *edge(program *re, size_t slot)
{
    instruction *node = &re->code[slot / 2];
    return (slot & 1) ? &node->branch : &node->next;
}

/**
 * @brief Closes all free outputs of the fragment to the specified instruction.
 * @param re Live program.
 * @param part A fragment with a non-empty list of outputs.
 * @param target The number of the following instruction.
 * @return Returns nothing; converts the list to ready transitions.
 */
static void patch(program *re, fragment part, size_t target)
{
    size_t slot = part.first;
    while (slot != SIZE_MAX)
    {
        size_t *field = edge(re, slot);
        size_t next = *field;
        *field = target;
        slot = next;
    }
}

/**
 * @brief Counts one scalar of the sample.
 * @param re Parse status with strict UTF-8 input.
 * @return Scalar or zero with fixed end/incorrect encoding error.
 */
static uint32_t read_scalar(program *re)
{
    uint32_t value = 0;
    size_t used = tkui_utf8_decode_scalar(re->p, re->left, &value);
    if (!used)
    {
        re->failed = 1;
    }
    re->p += used;
    re->left -= used;
    return value;
}

/**
 * @brief Adds the range of the current class.
 * @param re A parser with a selected array of ranges.
 * @param first First scalar enabled.
 * @param last The last included scalar, not less than first.
 * @return Returns nothing; an incorrect interval rejects the whole sample.
 */
static void add_range(program *re, uint32_t first, uint32_t last)
{
    char_range *range;
    if (first > last || re->range_count >= re->range_capacity)
    {
        re->failed = 1;
        return;
    }
    range = &re->ranges[re->range_count++];
    range->first = first;
    range->last = last;
}

/**
 * @brief Counts a scalar or shielded class from a sample.
 * @param re The state immediately before the element.
 * @param special Output 1 for the class stored in re->ranges.
 * @return A literal scalar or zero for class/error.
 */
static uint32_t class_item(program *re, int *special)
{
    uint32_t c = read_scalar(re);
    *special = 0;
    if (c != '\\')
    {
        return c;
    }
    c = read_scalar(re);
    switch (c)
    {
        case 'n':
            return '\n';
        case 'r':
            return '\r';
        case 't':
            return '\t';
        case 'w':
            add_range(re, 'A', 'Z');
            add_range(re, 'a', 'z');
            add_range(re, '_', '_');
            add_range(re, '0', '9');
            break;
        case 'd':
            add_range(re, '0', '9');
            break;
        case 's':
            add_range(re, '\t', '\r');
            add_range(re, ' ', ' ');
            break;
        default:
            return c;
    }
    *special = 1;
    return 0;
}

/**
 * @brief Builds the statement of the class in square brackets.
 * @param re The state after the opening bracket.
 * @return A single-scaler fragment or a fragment with a fixed error.
 */
static fragment parse_class(program *re)
{
    fragment f = emit(re, OP_CLASS);
    instruction *node = &re->code[f.start];
    node->ranges = re->range_count;
    if (*re->p == '^')
    {
        read_scalar(re);
        node->negative = 1;
    }
    while (re->left && *re->p != ']' && !re->failed)
    {
        int special;
        uint32_t first = class_item(re, &special), last = first;
        if (special)
        {
            continue;
        }
        if (re->left > 1 && *re->p == '-' && re->p[1] != ']')
        {
            read_scalar(re);
            last = class_item(re, &special);
            if (special)
            {
                re->failed = 1;
            }
        }
        add_range(re, first, last);
    }
    if (read_scalar(re) != ']' || node->ranges == re->range_count)
    {
        re->failed = 1;
    }
    node->count = re->range_count - node->ranges;
    return f;
}

static fragment parse_alternatives(program *re, unsigned depth);

/**
 * @brief Decomposes a single atom and the next quantizer.
 * @param re The parser state at the beginning of the atom.
 * @param depth The depth of the nesting groups, not more than 128.
 * @return The program fragment to be linked.
 */
static fragment parse_atom(program *re, unsigned depth)
{
    uint32_t c = *re->p;
    fragment f;
    if (!(re->flags & TKUI_CODE_SEARCH_REGEX))
    {
        f = emit(re, OP_CHAR);
        re->code[f.start].scalar = read_scalar(re);
        return f;
    }
    if (c == '(')
    {
        read_scalar(re);
        if (depth >= 128)
        {
            re->failed = 1;
            return emit(re, OP_JUMP);
        }
        f = parse_alternatives(re, depth + 1);
        if (read_scalar(re) != ')')
        {
            re->failed = 1;
        }
    }
    else if (c == '[')
    {
        read_scalar(re);
        f = parse_class(re);
    }
    else if (c == '.' || c == '^' || c == '$')
    {
        read_scalar(re);
        f = emit(re, c == '.' ? OP_ANY : (c == '^' ? OP_BEGIN : OP_END));
    }
    else
    {
        int special;
        size_t first = re->range_count;
        if (c == '*' || c == '?' || c == '+')
        {
            re->failed = 1;
        }
        c = class_item(re, &special);
        f = emit(re, special ? OP_CLASS : OP_CHAR);
        re->code[f.start].ranges = first;
        re->code[f.start].count = re->range_count - first;
        re->code[f.start].scalar = c;
    }
    if (!re->failed && re->left && strchr("*+?", *re->p))
    {
        fragment branch = emit(re, OP_BRANCH);
        c = read_scalar(re);
        re->code[branch.start].next = f.start;
        branch.first = branch.last = branch.start * 2 + 1;
        if (c == '?')
        {
            *edge(re, f.last) = branch.first;
            branch.first = f.first;
        }
        else
        {
            patch(re, f, branch.start);
            if (c == '+')
            {
                branch.start = f.start;
            }
        }
        f = branch;
    }
    return f;
}

/**
 * @brief Link a sequence of adjacent atoms without deepening the stack.
 * @param re The state of the expression parser.
 * @param depth The depth of the brackets.
 * @return Concatenation fragment, empty sequence gives transition.
 */
static fragment parse_sequence(program *re, unsigned depth)
{
    fragment sequence = { 0, 0, 0 };
    int empty = 1;
    while (re->left && !re->failed)
    {
        fragment atom;
        if ((re->flags & TKUI_CODE_SEARCH_REGEX) && (*re->p == ')' || *re->p == '|'))
        {
            break;
        }
        atom = parse_atom(re, depth);
        if (empty)
        {
            sequence = atom;
            empty = 0;
        }
        else if (!re->failed)
        {
            patch(re, sequence, atom.start);
            sequence.first = atom.first;
            sequence.last = atom.last;
        }
    }
    return empty ? emit(re, OP_JUMP) : sequence;
}

/**
 * @brief Combines alternatives of the same group.
 * @param re The state at the beginning of a group or expression.
 * @param depth The depth of the current group, zero for the outer level.
 * @return A fragment that combines ordered alternatives.
 */
static fragment parse_alternatives(program *re, unsigned depth)
{
    fragment left = parse_sequence(re, depth);
    while (!re->failed && (re->flags & TKUI_CODE_SEARCH_REGEX) && *re->p == '|')
    {
        fragment right, branch;
        read_scalar(re);
        right = parse_sequence(re, depth);
        if (re->failed)
        {
            break;
        }
        branch = emit(re, OP_BRANCH);
        re->code[branch.start].next = left.start;
        re->code[branch.start].branch = right.start;
        *edge(re, left.last) = right.first;
        left.last = right.last;
        left.start = branch.start;
    }
    return left;
}

/**
 * @brief Tests the scalar and single-character read instruction.
 * @param re A compiled expression.
 * @param node A statement with a literal, class, or dot.
 * @param c Scalar of text.
 * @return 1 if match, otherwise 0.
 */
static int consumes(const program *re, const instruction *node, uint32_t c)
{
    size_t i;
    int fold = (re->flags & TKUI_CODE_SEARCH_IGNORE_CASE) != 0;
    uint32_t folded = fold ? tkui_core_case_fold(c) : c;
    if (node->op == OP_ANY)
    {
        return c != '\n' && c != '\r';
    }
    if (node->op == OP_CHAR)
    {
        return folded == (fold ? tkui_core_case_fold(node->scalar) : node->scalar);
    }
    for (i = 0; i < node->count; ++i)
    {
        const char_range range = re->ranges[node->ranges + i];
        if ((range.first <= c && c <= range.last) ||
            (fold && tkui_core_case_fold(range.first) <= folded &&
             folded <= tkui_core_case_fold(range.last)))
        {
            return !node->negative;
        }
    }
    return node->negative;
}

/**
 * @brief Includes transitive transitions to read or accept instructions.
 * @param m Working memory of one search.
 * @param set A set of instructions on the given position, with the marks of the already encountered instructions.
 * @param entry Initial instruction.
 * @param origin The first byte of the path, inputs are processed in the origin decreasing order.
 * @param pos The current byte from the beginning of the document.
 * @return Returns nothing; each node is visited once per position.
 */
static void closure(matcher *m, state_set *set, size_t entry, size_t origin, size_t pos)
{
    size_t pending = 0;
    m->stack[pending++] = entry;
    while (pending)
    {
        size_t index = m->stack[--pending];
        instruction *node = &m->re.code[index];
        if (set->seen[index])
        {
            continue;
        }
        set->seen[index] = 1;
        switch (node->op)
        {
            case OP_BRANCH:
                m->stack[pending++] = node->branch;
                m->stack[pending++] = node->next;
                break;
            case OP_JUMP:
                m->stack[pending++] = node->next;
                break;
            case OP_BEGIN:
                if (!pos || m->text[pos - 1] == '\n')
                {
                    m->stack[pending++] = node->next;
                }
                break;
            case OP_END:
                if (pos == m->length || (m->text[pos] == '\r' && m->text[pos + 1] == '\n') ||
                    (m->text[pos] == '\n' && (!pos || m->text[pos - 1] != '\r')))
                {
                    m->stack[pending++] = node->next;
                }
                break;
            default:
                set->items[set->count].index = index;
                set->items[set->count++].origin = origin;
                break;
        }
    }
}

/**
 * @brief Finds the nearest match in a given direction in one pass.
 * @param m Live shot and working memory of the machine.
 * @param pos Initial byte, tested scalar limit.
 * @param limit The last allowed end byte, on the scalar boundary of pos to text length.
 * @param reverse If 0, selects the nearest start, otherwise the closest end to limit.
 * @param start The first byte of the found range.
 * @param end End of the found range.
 * @return 1 for coincidence, 0 for absence; if equally close, takes the longest.
 */
static int find_match(matcher *m, size_t pos, size_t limit, int reverse, size_t *start, size_t *end)
{
    state_set *current = &m->a, *next = &m->b;
    size_t best = SIZE_MAX, finish = 0;
    current->count = 0;
    memset(current->seen, 0, m->re.used);
    for (;;)
    {
        uint32_t c = 0;
        size_t i;
        size_t width =
            tkui_utf8_decode_scalar((const unsigned char *)m->text + pos, limit - pos, &c);
        state_set *swap;
        int at_word_edge = !m->word_edges || (m->word_edges[pos / 8] & (1u << (pos % 8)));
        /* Limit the launch and acceptance of paths so that the short alternative is also checked. */
        if ((reverse || best == SIZE_MAX) && at_word_edge)
        {
            closure(m, current, m->re.entry, pos, pos);
        }
        next->count = 0;
        memset(next->seen, 0, m->re.used);
        for (i = 0; i < current->count; ++i)
        {
            active_state state = current->items[i];
            const instruction *node = &m->re.code[state.index];
            if (!reverse && state.origin > best)
            {
                break;
            }
            if (node->op == OP_MATCH)
            {
                if (at_word_edge && (!m->word_edges || state.origin < pos))
                {
                    /* OP_MATCH is unique, and its first path has the earliest start. */
                    best = state.origin;
                    finish = pos;
                }
            }
            else if (width && consumes(&m->re, node, c))
            {
                closure(m, next, node->next, state.origin, pos + width);
            }
        }
        if (!width || (!reverse && !next->count && best != SIZE_MAX))
        {
            break;
        }
        pos += width;
        swap = next;
        next = current;
        current = swap;
    }
    if (best != SIZE_MAX)
    {
        *start = best;
        *end = finish;
        return 1;
    }
    return 0;
}

/**
 * @brief Releases all selections of a partially or fully prepared search.
 * @param m A working state initialized with zeros.
 * @return Returns nothing; the state is no longer searchable.
 */
static void matcher_free(matcher *m)
{
    free(m->text);
    free(m->word_edges);
    free(m->stack);
    free(m->a.seen);
    free(m->a.items);
    free(m->b.seen);
    free(m->b.items);
    free(m->re.code);
    free(m->re.ranges);
}

/**
 * @brief Compiles the sample and gets a stable snapshot of the document.
 * @param m A working state with zero initialization.
 * @param document The user's source document.
 * @param pattern A UTF-8 sample string with zero.
 * @param flags Public API options.
 * @return 1 on success, otherwise 0; matcher_free is required in both cases.
 */
static int matcher_init(matcher *m,
                        const tkui_code_document *document,
                        const char *pattern,
                        unsigned flags)
{
    program *re = &m->re;
    fragment expression, accept;
    size_t bytes, states;
    const unsigned valid_flags =
        TKUI_CODE_SEARCH_REGEX | TKUI_CODE_SEARCH_IGNORE_CASE | TKUI_CODE_SEARCH_WHOLE_WORD;
    if (!document || !pattern || (flags & ~valid_flags))
    {
        return 0;
    }
    bytes = strlen(pattern);
    /* Per atom and branching per byte, including empty alternatives. */
    if (bytes > (SIZE_MAX / sizeof(instruction) - 4) / 2 ||
        bytes > (SIZE_MAX / sizeof(char_range) - 4) / 2)
    {
        return 0;
    }
    re->capacity = re->range_capacity = bytes * 2 + 4;
    re->code = (instruction *)calloc(re->capacity, sizeof(*re->code));
    re->ranges = (char_range *)malloc(re->range_capacity * sizeof(*re->ranges));
    if (!re->code || !re->ranges)
    {
        return 0;
    }
    re->p = (const unsigned char *)pattern;
    re->left = bytes;
    re->flags = flags;
    expression = parse_alternatives(re, 0);
    if (re->failed || re->left)
    {
        return 0;
    }
    accept = emit(re, OP_MATCH);
    patch(re, expression, accept.start);
    re->entry = expression.start;
    states = re->used;
    m->a.items = (active_state *)malloc(states * sizeof(active_state));
    m->b.items = (active_state *)malloc(states * sizeof(active_state));
    m->a.seen = (unsigned char *)malloc(states);
    m->b.seen = (unsigned char *)malloc(states);
    m->stack = (size_t *)malloc((states * 2 + 1) * sizeof(size_t));
    m->length = tkui_code_document_length(document);
    m->text = m->length == SIZE_MAX ? NULL : (char *)malloc(m->length + 1);
    if (!m->text || !m->a.items || !m->b.items || !m->a.seen || !m->b.seen || !m->stack ||
        tkui_code_document_read(document, 0, m->text, m->length) != m->length)
    {
        return 0;
    }
    m->text[m->length] = 0;
    if (flags & TKUI_CODE_SEARCH_WHOLE_WORD)
    {
        /* One bit per UTF-8 position limits memory usage on large documents. */
        m->word_edges = (unsigned char *)calloc(m->length / 8 + 1, 1);
        return m->word_edges && tkui_word_grapheme_bits(m->text, m->length, m->word_edges);
    }
    return 1;
}

/**
 * @brief Checks the borders of the area on the document snapshot.
 * @param document The document from which the snapshot was taken is not NULL.
 * @param m A live snapshot of the document, not NULL.
 * @param range The ordered range in UTF-8 bytes; NULL means the entire document.
 * @return 1 for the area on the boundaries of the graph, otherwise 0.
 */
static int valid_search_range(const tkui_code_document *document,
                              const matcher *m,
                              const tkui_code_selection *range)
{
    return !range ||
           (range->anchor <= range->caret && range->caret <= m->length &&
            (!range->anchor ||
             tkui_code_document_next(document,
                                     tkui_code_document_previous(document, range->anchor)) ==
                 range->anchor) &&
            (!range->caret ||
             tkui_code_document_next(
                 document, tkui_code_document_previous(document, range->caret)) == range->caret));
}

/* The range contract, search direction and result codes are described in the header. */
int tkui_code_search_in_range(const tkui_code_document *document,
                              const char *pattern,
                              unsigned flags,
                              const tkui_code_selection *range,
                              size_t from,
                              int reverse,
                              size_t *start,
                              size_t *end)
{
    matcher m = { 0 };
    int result = -1;
    if (start && end && matcher_init(&m, document, pattern, flags) &&
        valid_search_range(document, &m, range))
    {
        size_t left = range ? range->anchor : 0;
        size_t right = range ? range->caret : m.length;
        if (from >= left && from <= right && ((unsigned char)m.text[from] & 0xc0) != 0x80)
        {
            result =
                find_match(&m, reverse ? left : from, reverse ? from : right, reverse, start, end);
        }
    }
    matcher_free(&m);
    return result;
}

/* The contract, UTF-8 offsets and error codes are described in the public header. */
int tkui_code_search(const tkui_code_document *document,
                     const char *pattern,
                     unsigned flags,
                     size_t from,
                     size_t *start,
                     size_t *end)
{
    return tkui_code_search_in_range(document, pattern, flags, NULL, from, 0, start, end);
}

/* The search boundary contract and result codes are described in the public header. */
int tkui_code_search_previous(const tkui_code_document *document,
                              const char *pattern,
                              unsigned flags,
                              size_t before,
                              size_t *start,
                              size_t *end)
{
    return tkui_code_search_in_range(document, pattern, flags, NULL, before, 1, start, end);
}

/**
 * @brief Selects to continue the non-intersecting search with the empty match being processed.
 * @param m Verified UTF-8 snapshot.
 * @param start Start of previous match.
 * @param end End of previous match.
 * @return Next byte or SIZE_MAX after an empty match at the end of the text.
 */
static size_t after_match(const matcher *m, size_t start, size_t end)
{
    uint32_t scalar;
    if (end != start)
    {
        return end;
    }
    if (end == m->length)
    {
        return SIZE_MAX;
    }
    return end +
           tkui_utf8_decode_scalar((const unsigned char *)m->text + end, m->length - end, &scalar);
}

int tkui_code_count_matches(const tkui_code_document *document,
                            const char *pattern,
                            unsigned flags,
                            size_t *count)
{
    matcher m = { 0 };
    size_t pos = 0, start, end, matches = 0;
    int ok = count && matcher_init(&m, document, pattern, flags);
    if (ok)
    {
        while (pos != SIZE_MAX && find_match(&m, pos, m.length, 0, &start, &end))
        {
            ++matches;
            pos = after_match(&m, start, end);
        }
        *count = matches;
    }
    matcher_free(&m);
    return ok;
}

/* The contract and atomicity of the allocations installation are described in the public header. */
tkui_status tkui_code_select_matches_in_range(tkui_code_document *document,
                                              const char *pattern,
                                              unsigned flags,
                                              const tkui_code_selection *range,
                                              size_t *count)
{
    matcher m = { 0 };
    tkui_code_selection *selections = NULL;
    size_t pos = 0, start, end, used = 0, capacity = 0;
    tkui_status status = TKUI_ERROR_ARGUMENT;

    if (count && matcher_init(&m, document, pattern, flags) &&
        valid_search_range(document, &m, range))
    {
        size_t limit = range ? range->caret : m.length;
        pos = range ? range->anchor : 0;
        status = TKUI_OK;
        while (pos <= limit && find_match(&m, pos, limit, 0, &start, &end))
        {
            pos = after_match(&m, start, end);
            /* When editing highlights, it is important to replace exactly the same text. */
            if (start == end ||
                (start && tkui_code_document_next(
                              document, tkui_code_document_previous(document, start)) != start) ||
                tkui_code_document_next(document, tkui_code_document_previous(document, end)) !=
                    end)
            {
                continue;
            }
            if (used == capacity)
            {
                const size_t max_capacity = SIZE_MAX / sizeof(*selections);
                size_t next =
                    capacity < max_capacity / 2 ? (capacity ? capacity * 2 : 16) : max_capacity;
                tkui_code_selection *grown =
                    next > capacity ? realloc(selections, next * sizeof(*selections)) : NULL;
                if (!grown)
                {
                    status = TKUI_ERROR_MEMORY;
                    break;
                }
                selections = grown;
                capacity = next;
            }
            selections[used].anchor = start;
            selections[used].caret = end;
            ++used;
        }
    }
    matcher_free(&m);
    if (status == TKUI_OK && used)
    {
        status = tkui_code_document_set_selections(document, selections, used);
    }
    free(selections);
    if (status == TKUI_OK)
    {
        *count = used;
    }
    return status;
}

/* The contract and result codes are described in the public header. */
tkui_status tkui_code_select_matches(tkui_code_document *document,
                                     const char *pattern,
                                     unsigned flags,
                                     size_t *count)
{
    return tkui_code_select_matches_in_range(document, pattern, flags, NULL, count);
}

typedef struct replacement_buffer
{
    char *text;
    size_t used, capacity;
} replacement_buffer;

/**
 * @brief Adds bytes and supports a terminating NUL.
 * @param buffer Independent work output.
 * @param text Borrowed range, not NULL.
 * @param length The number of bytes to add.
 * @return 1 for success, 0 for overflow or memory shortage.
 */
static int append_bytes(replacement_buffer *buffer, const char *text, size_t length)
{
    size_t needed;
    if (length >= SIZE_MAX - buffer->used)
    {
        return 0;
    }
    needed = buffer->used + length + 1;
    if (needed > buffer->capacity)
    {
        size_t capacity = needed > SIZE_MAX / 2 ? needed : needed * 2;
        char *out = (char *)realloc(buffer->text, capacity);
        if (!out)
        {
            return 0;
        }
        buffer->text = out;
        buffer->capacity = capacity;
    }
    memcpy(buffer->text + buffer->used, text, length);
    buffer->used += length;
    buffer->text[buffer->used] = 0;
    return 1;
}

/**
 * @brief Exhibits references to matching and shielded characters in a RegEx template.
 * @param out The changeable buffer of the formed transaction, not NULL.
 * @param replacement Borrowed UTF-8 pattern with zero, not NULL.
 * @param match Borrowing the beginning of the match found in UTF-8, not NULL.
 * @param length The length of the match in bytes.
 * @param flags Source search flags.
 * @return 0 for memory error, otherwise 1.
 */
static int append_replacement(replacement_buffer *out,
                              const char *replacement,
                              const char *match,
                              size_t length,
                              unsigned flags)
{
    if (!(flags & TKUI_CODE_SEARCH_REGEX))
    {
        return append_bytes(out, replacement, strlen(replacement));
    }

    const char *mark = strpbrk(replacement, "$\\");
    while (mark)
    {
        const char *value = mark;
        size_t bytes = 1, consumed = 1;
        if (!append_bytes(out, replacement, (size_t)(mark - replacement)))
        {
            return 0;
        }
        if (*mark == '$' && (mark[1] == '&' || mark[1] == '0'))
        {
            value = match;
            bytes = length;
            consumed = 2;
        }
        else if (*mark == '$' && mark[1] == '$')
        {
            consumed = 2;
        }
        else if (*mark == '\\')
        {
            switch (mark[1])
            {
                case 'n':
                    value = "\n";
                    break;
                case 't':
                    value = "\t";
                    break;
                case '\\':
                    value = "\\";
                    break;
            }
            /* The unknown sequence remains a literal text. */
            consumed = value == mark ? 1 : 2;
        }
        if (!append_bytes(out, value, bytes))
        {
            return 0;
        }
        replacement = mark + consumed;
        mark = strpbrk(replacement, "$\\");
    }
    return append_bytes(out, replacement, strlen(replacement));
}

/**
 * @brief Prepares replacements in the base coordinates and publishes them in one revision.
 * @param document The UI thread document is editable, not NULL.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param replacement Borrowing UTF-8 substitution string with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range Borrowing boundaries by the graph in bytes; NULL means the entire document.
 * @param next A non-zero value searches for one match from the end of the main selection.
 * @param count Mandatory output of number of processed matches on success.
 * @return 1 for success, 0 for template, range, or memory error without partial editing.
 */
static int replace_matches(tkui_code_document *document,
                           const char *pattern,
                           const char *replacement,
                           unsigned flags,
                           const tkui_code_selection *range,
                           int next,
                           size_t *count)
{
    matcher m = { 0 };
    replacement_buffer out = { 0 };
    size_t left, pos, limit, first = 0, last = 0, matches = 0, start, end;
    int current = 0;
    int ok = count && tkui_utf8_validate(replacement) &&
             matcher_init(
                 &m, document, pattern, next ? flags & ~TKUI_CODE_SEARCH_REPLACE_CURRENT : flags) &&
             valid_search_range(document, &m, range);
    left = ok && range ? range->anchor : 0;
    pos = left;
    limit = ok && range ? range->caret : m.length;
    if (ok && next)
    {
        tkui_code_selection selection = tkui_code_document_selection(document, 0);
        size_t after = selection.anchor > selection.caret ? selection.anchor : selection.caret;
        size_t before = selection.anchor < selection.caret ? selection.anchor : selection.caret;
        /* Check the match in the context of the entire template and the source search scope. */
        if ((flags & TKUI_CODE_SEARCH_REPLACE_CURRENT) && before < after && before >= left &&
            after <= limit)
        {
            current =
                find_match(&m, before, after, 0, &start, &end) && start == before && end == after;
        }
        if (after > left && after <= limit)
        {
            pos = after;
        }
    }
    while (ok && pos <= limit)
    {
        if (!current && !find_match(&m, pos, limit, 0, &start, &end))
        {
            if (next && pos != left)
            {
                pos = left;
                continue;
            }
            break;
        }
        if (!matches)
        {
            first = start;
            if (start)
            {
                size_t previous = tkui_code_document_previous(document, start);
                if (tkui_code_document_next(document, previous) > start)
                {
                    first = previous;
                }
            }
            last = first;
        }
        ok = append_bytes(&out, m.text + last, start - last) &&
             append_replacement(&out, replacement, m.text + start, end - start, flags);
        ++matches;
        last = end;
        if (next)
        {
            break;
        }
        pos = after_match(&m, start, end);
    }
    if (ok && matches)
    {
        /* The document operation requires bounds of the graph; preserve intact parts of the edge graphs. */
        if (last)
        {
            size_t previous = tkui_code_document_previous(document, last);
            size_t right = tkui_code_document_next(document, previous);
            if (right > last)
            {
                ok = append_bytes(&out, m.text + last, right - last);
                last = right;
            }
        }
        if (ok)
        {
            ok = tkui_code_document_replace(document, first, last, out.text) == TKUI_OK;
        }
    }
    if (ok)
    {
        *count = matches;
    }
    free(out.text);
    matcher_free(&m);
    return ok;
}

/**
 * @brief Replaces all non-intersecting matches in the specified area.
 * @param document The UI thread document is editable, not NULL.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param replacement Borrowing UTF-8 substitution string with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range Borrowing boundaries by the graph in bytes; NULL means the entire document.
 * @param count Mandatory output of the number of matches on success.
 * @return 1 for success, 0 for failure without document modification.
 */
int tkui_code_replace_all_in_range(tkui_code_document *document,
                                   const char *pattern,
                                   const char *replacement,
                                   unsigned flags,
                                   const tkui_code_selection *range,
                                   size_t *count)
{
    return replace_matches(document, pattern, replacement, flags, range, 0, count);
}

/**
 * @brief Replaces the nearest match to the right, starting the search over again if necessary.
 * @param document The UI thread document is editable, not NULL.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param replacement Borrowing UTF-8 substitution string with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range Borrowing boundaries by the graph in bytes; NULL means the entire document.
 * @param count Mandatory output of the number of matches (0 or 1) on success.
 * @return 1 for success, 0 for failure without document modification.
 */
int tkui_code_replace_next_in_range(tkui_code_document *document,
                                    const char *pattern,
                                    const char *replacement,
                                    unsigned flags,
                                    const tkui_code_selection *range,
                                    size_t *count)
{
    return replace_matches(document, pattern, replacement, flags, range, 1, count);
}

/* The contract and result codes are described in the public header. */
int tkui_code_replace_all(tkui_code_document *document,
                          const char *pattern,
                          const char *replacement,
                          unsigned flags,
                          size_t *count)
{
    return tkui_code_replace_all_in_range(document, pattern, replacement, flags, NULL, count);
}
