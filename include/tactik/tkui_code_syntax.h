/** @file tkui_code_syntax.h @brief Background parsing of document revisions and UTF-8 search. */
#ifndef TACTIK_TKUI_CODE_SYNTAX_H
#define TACTIK_TKUI_CODE_SYNTAX_H

#include "tkui_code_document.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

typedef struct tkui_code_syntax tkui_code_syntax;

/** @brief Built-in topic indexes and a separate range of custom token categories. */
typedef enum tkui_code_token_kind
{
    TKUI_CODE_TOKEN_PLAIN,
    TKUI_CODE_TOKEN_KEYWORD,
    TKUI_CODE_TOKEN_TYPE,
    TKUI_CODE_TOKEN_NUMBER,
    TKUI_CODE_TOKEN_STRING,
    TKUI_CODE_TOKEN_COMMENT,
    TKUI_CODE_TOKEN_DIRECTIVE,
    TKUI_CODE_TOKEN_OPERATOR,
    TKUI_CODE_TOKEN_COUNT, /**< Only the number of built-in styles; no custom categories. */
    TKUI_CODE_TOKEN_CUSTOM_FIRST = 256, /**< The first application category identifier. */
    TKUI_CODE_TOKEN_CUSTOM_LAST = 65535 /**< Last valid identifier inclusive. */
} tkui_code_token_kind;

/** @brief An UTF-8 range with a built-in or custom token category. */
typedef struct tkui_code_span
{
    size_t start;
    size_t end;
    tkui_code_token_kind kind;
} tkui_code_span;

/** @brief Tree-sitter coordinate: the string starting at zero and the number of bytes from its beginning. */
typedef struct tkui_code_point
{
    size_t row;
    size_t column;
} tkui_code_point;

/** @brief Change from the previous successful parser call, including consolidated revisions. */
typedef struct tkui_code_parse_edit
{
    size_t start;
    size_t old_end;
    size_t new_end;
    tkui_code_point start_point;
    tkui_code_point old_end_point;
    tkui_code_point new_end_point;
} tkui_code_parse_edit;

/**
 * @brief Adds a token to the background parser output.
 * @param sink The opaque receiver borrowed from the parse call.
 * @param span A non-empty UTF-8 range, after the previous token, without intersection.
 * @return 1 for success, 0 for incorrect range or out of memory.
 */
typedef int (*tkui_code_emit_fn)(void *sink, tkui_code_span span);

/**
 * @brief Parses the non-modifiable version of the text on the selected editor thread.
 * @param user The adapter context borrowed before the service was destroyed; assume NULL.
 * @param text Strict UTF-8 with zero, valid until return.
 * @param length The size of text in non-zero bytes.
 * @param edit Modifying the old tree; NULL requires a complete build.
 * @param emit The receiver of all new version ordered tokens.
 * @param sink The emit context, valid only until return.
 * @return 1 for successful parsing; 0 for the next call to get edit=NULL.
 */
typedef int (*tkui_code_parse_fn)(void *user,
                                  const char *text,
                                  size_t length,
                                  const tkui_code_parse_edit *edit,
                                  tkui_code_emit_fn emit,
                                  void *sink);

/** @brief Pre-made language schemes; colors are set by the general editor theme. */
typedef enum tkui_code_language
{
    TKUI_CODE_LANGUAGE_C,
    TKUI_CODE_LANGUAGE_CPP,
    TKUI_CODE_LANGUAGE_PYTHON,
    TKUI_CODE_LANGUAGE_JAVASCRIPT,
    TKUI_CODE_LANGUAGE_TYPESCRIPT,
    TKUI_CODE_LANGUAGE_JAVA,
    TKUI_CODE_LANGUAGE_CSHARP,
    TKUI_CODE_LANGUAGE_GO,
    TKUI_CODE_LANGUAGE_RUST,
    TKUI_CODE_LANGUAGE_PHP,
    TKUI_CODE_LANGUAGE_SWIFT,
    TKUI_CODE_LANGUAGE_KOTLIN,
    TKUI_CODE_LANGUAGE_RUBY,
    TKUI_CODE_LANGUAGE_SQL,
    TKUI_CODE_LANGUAGE_BASH,
    TKUI_CODE_LANGUAGE_COUNT
} tkui_code_language;

/**
 * @brief Returns static comment rules and autopair for the ready language.
 * @param language The language from TKUI_CODE_LANGUAGE_* to COUNT.
 * @param result Required output with borrowed static pointers.
 * @return OK or ARGUMENT; if error, the result is saved. No memory is allocated.
 */
tkui_status tkui_code_editing_rules_preset(tkui_code_language language,
                                           tkui_code_editing_rules *result);

/**
 * @brief Returns a ready-made lexical parser for the create or set_parser editor.
 * @param language The language from TKUI_CODE_LANGUAGE_* to COUNT.
 * @return Static callback or NULL for unknown language. Callback context is not used: pass
 * NULL. The parser does not store the state and parses the entire snapshot; in-line
 * interpolation and nested languages are not separately highlighted.
 */
tkui_code_parse_fn tkui_code_syntax_preset(tkui_code_language language);

/** @brief The way the custom rule is mapped; no regular expressions are used. */
typedef enum tkui_code_syntax_match
{
    TKUI_CODE_SYNTAX_WORD,   /**< Integer identifier: letters, numbers, _, and UTF-8 bytes. */
    TKUI_CODE_SYNTAX_SYMBOL, /**< A literal sequence of characters. */
    TKUI_CODE_SYNTAX_LINE,   /**< From start to CR/LF, without including string break. */
    TKUI_CODE_SYNTAX_REGION, /**< From start to end inclusive, e.g. a string or a comment. */
    TKUI_CODE_SYNTAX_NUMBER  /**< A decimal, binary, or hexadecimal number. */
} tkui_code_syntax_match;

/** @brief Custom rule flags. */
enum
{
    TKUI_CODE_SYNTAX_IGNORE_CASE = 1, /**< Ignore ASCII start and end registers. */
    TKUI_CODE_SYNTAX_MULTILINE = 2,   /**< REGION may cross CR/LF. */
    TKUI_CODE_SYNTAX_NESTED = 4       /**< REGION allows nested start/end pairs. */
};

/**
 * @brief A copyable rule; the first matching rule in the array takes precedence. WORD does not
 * start with a number and does not match any part of the identifier. Uncolored identifiers are
 * skipped to the next explicit delimiter. The PLAIN rule protects the range.
 */
typedef struct tkui_code_syntax_rule
{
    tkui_code_syntax_match match;
    tkui_code_token_kind token; /**< Style from tkui_code_theme, including PLAIN. */
    const char *start;          /**< Non-empty strict UTF-8 with zero; for NUMBER only NULL. */
    const char *end;            /**< Non-empty UTF-8 for REGION; for the rest only NULL. */
    unsigned flags; /**< Flags above; MULTILINE and NESTED are only allowed for REGION. */
    char escape;    /**< ASCII shielding character REGION or 0; CR/LF are prohibited. */
} tkui_code_syntax_rule;

/**
 * @brief Creates a backlight based on an independent copy of the user rules.
 * @param rules The array to be copied and its rows; NULL is allowed only if count=0.
 * @param count The number of rules; zero disables all tokens.
 * @param syntax Required output, reset on error. Release via syntax_destroy.
 * @return OK, argument/UTF-8 or memory/stream creation error. Rules can be changed and released
 * after return. The parsing of the full snapshot is done in the workflow.
 */
tkui_status tkui_code_syntax_create_rules(const tkui_code_syntax_rule *rules,
                                          size_t count,
                                          tkui_code_syntax **syntax);

/**
 * @brief Creates a background parser for a single document.
 * @param parser Language adapter or NULL for the built-in C/C++ reader.
 * @param user The parser context without ownership transfer, for example NULL.
 * @return New object or NULL on memory/thread creation error.
 */
tkui_code_syntax *tkui_code_syntax_create(tkui_code_parse_fn parser, void *user);

/**
 * @brief Stops the flow and releases the queue and all results.
 * @param syntax Object from create or NULL; call from owner's stream.
 * @return Returns nothing; after returning, the parser is not called again.
 */
void tkui_code_syntax_destroy(tkui_code_syntax *syntax);

/**
 * @brief Queues a revision, copying only the changed range between adjacent revisions.
 * @param syntax Owner service, not NULL.
 * @param document Document from the same UI thread, not NULL; not passed to the background stream.
 * @return 1 for acceptance of version, 0 for error; re-sending is allowed.
 */
int tkui_code_syntax_submit(tkui_code_syntax *syntax, const tkui_code_document *document);

/**
 * @brief Receives tokens of a specific sent version without waiting for a stream.
 * @param syntax Owner service, not NULL.
 * @param revision The required version of the document.
 * @param spans Required output; the service array is valid until the next successful change of
 * the result in poll or destroy. For an empty array, allow NULL.
 * @param count Mandatory output of number of tokens, search visible ranges can be binary search.
 * @return 1 when ready, 0 in process, -1 when error/outdated.
 */
int tkui_code_syntax_poll(tkui_code_syntax *syntax,
                          uint64_t revision,
                          const tkui_code_span **spans,
                          size_t *count);

/** @brief Search options; without flags the sample is a UTF-8 string literal. */
enum
{
    TKUI_CODE_SEARCH_REGEX = 1,
    TKUI_CODE_SEARCH_IGNORE_CASE = 2,
    /** The match must be non-empty and must start and end on Unicode word boundaries. */
    TKUI_CODE_SEARCH_WHOLE_WORD = 4,
    /** For replace_next: replace the highlighted match before searching for the next. */
    TKUI_CODE_SEARCH_REPLACE_CURRENT = 8
};

/**
 * @brief Finds the first longest match starting from the given byte.
 * @param document The owner's document, not NULL.
 * @param pattern UTF-8 pattern with zero. RegEx supports groups, |, [], [^], ranges, period,
 * ^/$ by lines, *+?, shielding and the \d, \w, \s (ASCII) classes.
 * @param flags TKUI_CODE_SEARCH_* bits; case mapping is Unicode simple fold.
 * @param from Byte start search from zero to length, at the border of the UTF-8 scalar.
 * @param start Requires the first byte of the match output.
 * @param end The mandatory output of the first byte after the match, can be equal to start.
 * @return 1 for match, 0 if not found, -1 for incorrect input or memory error.
 */
int tkui_code_search(const tkui_code_document *document,
                     const char *pattern,
                     unsigned flags,
                     size_t from,
                     size_t *start,
                     size_t *end);

/**
 * @brief Matches the nearest left end; if the ends are equal, the longest one is chosen.
 * @param document Borrowed document, not NULL.
 * @param pattern Borrowed UTF-8 with zero and tkui_code_search syntax, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param before The maximum byte of the end of the match, at the UTF-8 scalar boundary.
 * @param start The required output of the first match byte, separate from the end.
 * @param end Mandatory output of the first byte after the match, separate from start.
 * @return 1 for match, 0 for absence, -1 for incorrect input or memory error.
 */
int tkui_code_search_previous(const tkui_code_document *document,
                              const char *pattern,
                              unsigned flags,
                              size_t before,
                              size_t *start,
                              size_t *end);

/**
 * @brief Searches for matches within the range, preserving the context of lines and words
 *     throughout the document.
 * @param document Borrowed document, not NULL.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range The borrowed anchor..caret range in bytes on the edge of the graph, including
 *     the right edge for empty matches; NULL means the entire document.
 * @param from The initial byte of the search within the range, at the UTF-8 scalar boundary.
 * @param reverse At 0 searches from from to the end of the range, otherwise from from to the
 *     beginning.
 * @param start Requires the first byte of the match output.
 * @param end Mandatory output byte immediately after matching.
 * @return 1 for match, 0 for absence, -1 for invalid arguments or error.
 */
int tkui_code_search_in_range(const tkui_code_document *document,
                              const char *pattern,
                              unsigned flags,
                              const tkui_code_selection *range,
                              size_t from,
                              int reverse,
                              size_t *start,
                              size_t *end);

/**
 * @brief Counts non-intersecting matches on one image and with one machine.
 * @param document A non-null, borrowed document on its UI thread.
 * @param pattern UTF-8 pattern with zero, as in search.
 * @param flags TKUI_CODE_SEARCH_* flags.
 * @param count Mandatory output of the exact number of matches; saved on error.
 * @return 1 for success, 0 for template/memory error.
 */
int tkui_code_count_matches(const tkui_code_document *document,
                            const char *pattern,
                            unsigned flags,
                            size_t *count);

/**
 * @brief Highlights non-intersecting matches that are entirely composed of graphs.
 * @param document The UI thread document is editable, not NULL.
 * @param pattern The borrowed UTF-8 pattern, as in tkui_code_search, is not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param count Mandatory output of the number of selections; saved if error.
 * @return OK either template or memory error. If there are no matches, even if they are all
 * empty, keeps the current selection. The text remains the same.
 */
tkui_status tkui_code_select_matches(tkui_code_document *document,
                                     const char *pattern,
                                     unsigned flags,
                                     size_t *count);

/**
 * @brief Atomarly selects non-empty coincidences on the boundaries of graphs within the domain.
 * @param document The UI thread document is editable, not NULL.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range The borrowed anchor..caret range in bytes on the graphics borders; NULL means
 *     the entire document.
 * @param count Mandatory exit of the number of allocations on success.
 * @return OK or error; if no match, the previous selections are retained.
 */
tkui_status tkui_code_select_matches_in_range(tkui_code_document *document,
                                              const char *pattern,
                                              unsigned flags,
                                              const tkui_code_selection *range,
                                              size_t *count);

/**
 * @brief Replaces non-intersecting matches with one undo transaction.
 * @param document The owner of the changeable document, not NULL.
 * @param pattern UTF-8 pattern, as in search.
 * @param replacement UTF-8 string. RegEx $& and $0 insert a match, $$ a dollar, `\\n` an LF,
 *     `\\t` a TAB, `\\\\` a backslash. A normal search inserts the string literally.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param count Mandatory output of the number of matches on success.
 * @return 1 for success (including zero substitutions), 0 for failure without document
 *     modification.
 */
int tkui_code_replace_all(tkui_code_document *document,
                          const char *pattern,
                          const char *replacement,
                          unsigned flags,
                          size_t *count);

/**
 * @brief Replaces all matches in the area with one undo operation.
 * @param document The UI thread document is editable, not NULL.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param replacement Borrowing UTF-8 string with zero, not NULL; syntax as in replace_all.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range The borrowed anchor..caret area in bytes at the edge of the graph; NULL means
 *     the entire document. An empty match at the right edge is included.
 * @param count Mandatory exit number of replacements on success.
 * @return 1 on success, including no matches, otherwise 0 without corrections.
 */
int tkui_code_replace_all_in_range(tkui_code_document *document,
                                   const char *pattern,
                                   const char *replacement,
                                   unsigned flags,
                                   const tkui_code_selection *range,
                                   size_t *count);

/**
 * @brief Replaces one match starting from the right edge of the primary selection. If there are
 *     no matches to the right or the selection is outside the range, the search starts from the
 *     beginning of the selection. With REPLACE_CURRENT, a non-empty primary selection is
 *     checked for an exact match first.
 * @param document The UI thread document is editable, not NULL.
 * @param pattern Borrowed UTF-8 pattern with zero, not NULL.
 * @param replacement Borrowing UTF-8 string with zero, not NULL; syntax as in replace_all.
 * @param flags TKUI_CODE_SEARCH_* bits.
 * @param range The borrowed anchor..caret area in bytes at the edge of the graph; NULL means
 *     the entire document. An empty match at the right edge is included.
 * @param count Mandatory output of the number of processed matches (0 or 1) on success.
 * @return 1 on success, including no matches, otherwise 0 without document modification.
 */
int tkui_code_replace_next_in_range(tkui_code_document *document,
                                    const char *pattern,
                                    const char *replacement,
                                    unsigned flags,
                                    const tkui_code_selection *range,
                                    size_t *count);

#ifdef __cplusplus
}
#endif
#endif
