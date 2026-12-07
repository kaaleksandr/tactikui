/** @file tkui_code_syntax.c @brief Ready language schemes and background analysis queue. */
#include "tactik/tkui_code_syntax.h"
#include "tkui_code_syntax_rules.h"
#include "tkui_code_token_internal.h"
#include <SDL3/SDL_atomic.h>
#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_thread.h>
#include <stdlib.h>
#include <string.h>

/** @brief An isolated revision contains only replacement bytes. */
typedef struct syntax_job
{
    struct syntax_job *next;
    size_t start, old_end, new_end, length;
    uint64_t revision;
    int reset;
    char bytes[];
} syntax_job;

/** @brief A list of ranges that remains unchanged after publication. */
typedef struct syntax_result
{
    SDL_AtomicInt refs;
    tkui_code_span *spans;
    size_t count, capacity;
    const char *text;
    size_t length;
    int failed;
} syntax_result;

struct tkui_code_syntax
{
    SDL_Thread *thread;
    SDL_Mutex *mutex;
    SDL_Condition *changed;
    syntax_job *head, *tail;
    syntax_result *ready, *display;
    tkui_code_parse_fn parser;
    void *user;
    /* Only the copied custom rules belong to the service itself. */
    void (*destroy_user)(void *context);
    const tkui_code_document *document;
    uint64_t submitted, completed;
    int stopping, done, failed;
};

/**
 * @brief Releases the reference to common ranges.
 * @param result The result with a separate reference of the calling stream or NULL.
 * @return Returns nothing; the last reference frees the array.
 */
static void result_release(syntax_result *result)
{
    if (result && SDL_AtomicDecRef(&result->refs))
    {
        free(result->spans);
        free(result);
    }
}

/**
 * @brief Checks the range and saves it for the editor theme.
 * @param sink Working result, not NULL.
 * @param span An ordered semi-open range of bytes.
 * @return 1 for addition, 0 for contract violation or memory shortage.
 */
static int append_span(void *sink, tkui_code_span span)
{
    syntax_result *result = (syntax_result *)sink;
    if (result->failed || span.start >= span.end || span.end > result->length ||
        !tkui_code_token_kind_valid(span.kind) ||
        (result->count && result->spans[result->count - 1].end > span.start) ||
        ((unsigned char)result->text[span.start] & 0xc0) == 0x80 ||
        ((unsigned char)result->text[span.end] & 0xc0) == 0x80)
    {
        result->failed = 1;
        return 0;
    }
    if (result->count == result->capacity)
    {
        size_t capacity = result->capacity ? result->capacity * 2 : 64;
        tkui_code_span *spans;
        if (capacity <= result->capacity || capacity > SIZE_MAX / sizeof(*spans))
        {
            result->failed = 1;
            return 0;
        }
        spans = (tkui_code_span *)realloc(result->spans, capacity * sizeof(*spans));
        if (!spans)
        {
            result->failed = 1;
            return 0;
        }
        result->spans = spans;
        result->capacity = capacity;
    }
    result->spans[result->count++] = span;
    return 1;
}

/**
 * @brief Checks for ASCII digits without locale.
 * @param c The source byte.
 * @return Non-zero value for digits 0..9.
 */
static int digit(char c)
{
    return c >= '0' && c <= '9';
}

/**
 * @brief Checks the identifier letter, keeping UTF-8 sequences whole.
 * @param c Byte of verified text.
 * @return A non-zero value for a letter, underscore, or non-ASCII byte.
 */
static int letter(char c)
{
    return c == '_' || (unsigned char)c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

/**
 * @brief Distinguishes C/C++ types and keywords regardless of locale.
 * @param text The beginning of the identifier, not NULL.
 * @param length The size of the identifier in bytes.
 * @return The style of the identifier.
 */
static tkui_code_token_kind identifier(const char *text, size_t length)
{
    static const char *const types[] = { "bool",    "char",     "char8_t",  "char16_t", "char32_t",
                                         "double",  "float",    "int",      "long",     "short",
                                         "signed",  "size_t",   "unsigned", "void",     "wchar_t",
                                         "_Bool",   "int8_t",   "int16_t",  "int32_t",  "int64_t",
                                         "uint8_t", "uint16_t", "uint32_t", "uint64_t" };
    static const char *const keywords[] = { "alignas",        "alignof",      "and",
                                            "and_eq",         "asm",          "auto",
                                            "bitand",         "bitor",        "break",
                                            "case",           "catch",        "class",
                                            "compl",          "concept",      "const",
                                            "const_cast",     "consteval",    "constexpr",
                                            "constinit",      "continue",     "co_await",
                                            "co_return",      "co_yield",     "decltype",
                                            "default",        "delete",       "do",
                                            "dynamic_cast",   "else",         "enum",
                                            "explicit",       "export",       "extern",
                                            "false",          "for",          "friend",
                                            "goto",           "if",           "inline",
                                            "mutable",        "namespace",    "new",
                                            "noexcept",       "not",          "not_eq",
                                            "nullptr",        "operator",     "or",
                                            "or_eq",          "private",      "protected",
                                            "public",         "register",     "reinterpret_cast",
                                            "requires",       "restrict",     "return",
                                            "sizeof",         "static",       "static_assert",
                                            "static_cast",    "struct",       "switch",
                                            "template",       "this",         "thread_local",
                                            "throw",          "true",         "try",
                                            "typedef",        "typeid",       "typename",
                                            "union",          "using",        "virtual",
                                            "volatile",       "while",        "xor",
                                            "xor_eq",         "_Alignas",     "_Alignof",
                                            "_Atomic",        "_Generic",     "_Noreturn",
                                            "_Static_assert", "_Thread_local" };
    size_t i;
    for (i = 0; i < sizeof(types) / sizeof(types[0]); ++i)
    {
        if (text[0] == types[i][0] && length == strlen(types[i]) &&
            memcmp(text, types[i], length) == 0)
        {
            return TKUI_CODE_TOKEN_TYPE;
        }
    }
    for (i = 0; i < sizeof(keywords) / sizeof(keywords[0]); ++i)
    {
        if (text[0] == keywords[i][0] && length == strlen(keywords[i]) &&
            memcmp(text, keywords[i], length) == 0)
        {
            return TKUI_CODE_TOKEN_KEYWORD;
        }
    }
    return TKUI_CODE_TOKEN_PLAIN;
}

/**
 * @brief Finds the end of a raw C++ string literal with its own delimiter.
 * @param text A string with a zero at the end, not NULL.
 * @param start Byte position R.
 * @param length The length of the source.
 * @return End of the literal, including the quotation marks, or start if another token.
 */
static size_t raw_string(const char *text, size_t start, size_t length)
{
    size_t delimiter, open, i;
    if (text[start] != 'R' || text[start + 1] != '"')
    {
        return start;
    }
    delimiter = start + 2;
    open = delimiter;
    while (open < length && text[open] != '(' && open - delimiter < 16 &&
           (unsigned char)text[open] > ' ' && text[open] != ')' && text[open] != '\\')
    {
        ++open;
    }
    if (text[open] != '(')
    {
        return start;
    }
    for (i = open + 1; i < length; ++i)
    {
        size_t size = open - delimiter;
        if (text[i] == ')' && length - i > size + 1 &&
            memcmp(text + i + 1, text + delimiter, size) == 0 && text[i + size + 1] == '"')
        {
            return i + size + 2;
        }
    }
    return length;
}

/**
 * @brief Finds the end of a regular or raw literal with an optional prefix.
 * @param text A snapshot of the source with zero.
 * @param start Start of token, strictly to the end.
 * @param length Length of photo without zero.
 * @return Position after the literal or start for another token.
 */
static size_t literal_end(const char *text, size_t start, size_t length)
{
    size_t pos = start;
    char quote;
    if (text[pos] == 'u' || text[pos] == 'U' || text[pos] == 'L')
    {
        ++pos;
        if (text[start] == 'u' && text[pos] == '8')
        {
            ++pos;
        }
    }
    if (text[pos] == 'R')
    {
        size_t end = raw_string(text, pos, length);
        return end == pos ? start : end;
    }
    quote = text[pos];
    if (quote != '"' && quote != '\'')
    {
        return start;
    }
    ++pos;
    while (pos < length && text[pos] != '\n' && text[pos] != '\r')
    {
        char consumed = text[pos++];
        if (consumed == quote)
        {
            break;
        }
        if (consumed == '\\' && pos < length)
        {
            if (text[pos] == '\r' && text[pos + 1] == '\n')
            {
                ++pos;
            }
            ++pos;
        }
    }
    return pos;
}

/**
 * @brief Handles a single C/C++ token, including multiline comments and literals.
 * @param text Continuous UTF-8 with zero.
 * @param length The number of non-zero bytes.
 * @param start The start of the next token is strictly to length.
 * @return Non-empty range, plain text gets TKUI_CODE_TOKEN_PLAIN.
 */
static tkui_code_span next_token(const char *text, size_t length, size_t start)
{
    tkui_code_span span = { start, start + 1, TKUI_CODE_TOKEN_PLAIN };
    char c = text[start], next = text[span.end];
    size_t literal = literal_end(text, start, length);
    if (literal != start)
    {
        span.kind = TKUI_CODE_TOKEN_STRING;
        span.end = literal;
    }
    else if (c == '/' && next == '*')
    {
        span.kind = TKUI_CODE_TOKEN_COMMENT;
        ++span.end;
        while (span.end < length)
        {
            if (text[span.end] == '*' && text[span.end + 1] == '/')
            {
                span.end += 2;
                break;
            }
            ++span.end;
        }
    }
    else if ((c == '/' && next == '/') || c == '#')
    {
        span.kind = c == '#' ? TKUI_CODE_TOKEN_DIRECTIVE : TKUI_CODE_TOKEN_COMMENT;
        while (span.end < length)
        {
            if (text[span.end] == '\n')
            {
                size_t previous = span.end;
                if (previous > start && text[previous - 1] == '\r')
                {
                    --previous;
                }
                if (previous == start || text[previous - 1] != '\\')
                {
                    span.end = previous;
                    break;
                }
            }
            ++span.end;
        }
    }
    else if (letter(c))
    {
        while (letter(text[span.end]) || digit(text[span.end]))
        {
            ++span.end;
        }
        span.kind = identifier(text + start, span.end - start);
    }
    else if (digit(c) || (c == '.' && digit(next)))
    {
        span.kind = TKUI_CODE_TOKEN_NUMBER;
        while (
            letter(text[span.end]) || digit(text[span.end]) || text[span.end] == '.' ||
            (text[span.end] == '\'' && (letter(text[span.end + 1]) || digit(text[span.end + 1]))) ||
            ((text[span.end] == '+' || text[span.end] == '-') &&
             strchr("eEpP", text[span.end - 1])))
        {
            ++span.end;
        }
    }
    else if (strchr("(){}[]<>=!+-/*%&|^~?:;,.", c))
    {
        span.kind = TKUI_CODE_TOKEN_OPERATOR;
    }
    return span;
}

/** @brief Independent features of the vocabulary of ready languages. */
enum
{
    PRESET_SLASH = 1,
    PRESET_HASH = 2,
    PRESET_TRIPLE = 4,
    PRESET_BACKTICK = 8,
    PRESET_NESTED = 16,
    PRESET_SQL = 32,
    PRESET_VERBATIM = 64,
    PRESET_MULTILINE = 128
};

/** @brief The word lists are limited by spaces for exact matching. */
typedef struct language_preset
{
    const char *keywords;
    const char *types;
    unsigned flags;
} language_preset;

/* C++ preserves the existing lexicon with raw strings and directives. */
static const language_preset language_presets[TKUI_CODE_LANGUAGE_COUNT] = {
    { " auto break case const continue default do else enum extern for goto if inline register "
      "restrict return sizeof static struct switch typedef union volatile while _Alignas _Alignof "
      "_Atomic _Generic _Noreturn _Static_assert _Thread_local ",
      " void char short int long float double signed unsigned _Bool _Complex _Imaginary size_t "
      "int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t ",
      PRESET_SLASH },
    { " ", " ", PRESET_SLASH },
    { " False None True and as assert async await break class continue def del elif else except "
      "finally for from global if import in is lambda nonlocal not or pass raise return try "
      "while with yield match case ",
      " bool bytes bytearray complex dict float frozenset int list object range set str tuple ",
      PRESET_HASH | PRESET_TRIPLE },
    { " async await break case catch class const continue debugger default delete do else export "
      "extends false finally for from function get if import in instanceof let new null of return "
      "set static super switch this throw true try typeof undefined var void while with yield ",
      " Array BigInt Boolean Date Error Map Number Object Promise RegExp Set String Symbol ",
      PRESET_SLASH | PRESET_BACKTICK },
    { " abstract as asserts async await break case catch class const constructor continue declare "
      "debugger default delete do else enum export extends false finally for from function get if "
      "implements import in infer instanceof interface is keyof let namespace new null of override "
      "private protected public readonly return satisfies set static super switch this throw true "
      "try type typeof undefined var while with yield ",
      " any bigint boolean never number object string symbol unknown void Array Promise Record ",
      PRESET_SLASH | PRESET_BACKTICK },
    { " abstract assert break case catch class const continue default do else enum exports extends "
      "false final finally for if implements import instanceof interface native new null package "
      "private protected public record return sealed static strictfp super switch synchronized "
      "this throw throws transient true try var volatile while yield ",
      " boolean byte char double float int long short void String Object Integer Long Double ",
      PRESET_SLASH | PRESET_TRIPLE },
    { " abstract as async await base break case catch checked class const continue default delegate "
      "do else enum event explicit extern false finally fixed for foreach get if implicit in init "
      "interface internal is lock namespace new null operator out override params partial private "
      "protected public readonly record ref required return sealed set sizeof stackalloc static "
      "struct switch this throw true try typeof unchecked unsafe using var virtual volatile while "
      "with yield ",
      " bool byte char decimal double dynamic float int long object sbyte short string uint ulong "
      "ushort void ",
      PRESET_SLASH | PRESET_TRIPLE | PRESET_VERBATIM },
    { " break case chan const continue default defer else fallthrough false for func go goto if "
      "import interface map nil package range return select struct switch true type var ",
      " any bool byte complex64 complex128 error float32 float64 int int8 int16 int32 int64 rune "
      "string uint uint8 uint16 uint32 uint64 uintptr ",
      PRESET_SLASH | PRESET_BACKTICK },
    { " as async await break const continue crate dyn else enum extern false fn for if impl in let "
      "loop match mod move mut pub ref return self Self static struct super trait true type unsafe "
      "use where while ",
      " bool char str i8 i16 i32 i64 i128 isize u8 u16 u32 u64 u128 usize f32 f64 String Vec Option "
      "Result ",
      PRESET_SLASH | PRESET_NESTED | PRESET_MULTILINE },
    { " abstract and array as break callable case catch class clone const continue declare default "
      "die do echo else elseif empty enddeclare endfor endforeach endif endswitch endwhile enum "
      "eval exit extends false final finally fn for foreach function global goto if implements "
      "include include_once instanceof insteadof interface isset list match namespace new null or "
      "print private protected public readonly require require_once return static switch throw "
      "trait true try unset use var while xor yield ",
      " bool float int iterable mixed never object string void ",
      PRESET_SLASH | PRESET_HASH | PRESET_BACKTICK | PRESET_MULTILINE },
    { " actor as associatedtype async await break case catch class continue default defer deinit "
      "do else enum extension fallthrough false fileprivate for func guard if import in init inout "
      "internal is let nil nonisolated open operator private protocol public repeat rethrows "
      "return self Self some static struct subscript super switch throw throws true try typealias "
      "var where while ",
      " Any Bool Character Double Float Int Int8 Int16 Int32 Int64 String UInt Void Array Dictionary "
      "Optional Set ",
      PRESET_SLASH | PRESET_TRIPLE | PRESET_NESTED },
    { " abstract actual annotation as break by catch class companion const constructor continue "
      "crossinline data delegate do dynamic else enum expect external false final finally for fun "
      "get if import in infix init inline inner interface internal is lateinit noinline null "
      "object open operator out override package private protected public reified return sealed "
      "set super suspend tailrec this throw true try typealias val var vararg when where while ",
      " Any Boolean Byte Char Double Float Int Long Nothing Short String Unit Array List Map Set ",
      PRESET_SLASH | PRESET_TRIPLE | PRESET_NESTED },
    { " BEGIN END alias and begin break case class def defined do else elsif end ensure false for "
      "if in module next nil not or redo rescue retry return self super then true undef unless "
      "until when while yield ",
      " Array Class Float Hash Integer Module Object String Symbol ",
      PRESET_HASH | PRESET_BACKTICK | PRESET_MULTILINE },
    { " add all alter and as asc begin between by case check column commit constraint create cross "
      "database default delete desc distinct drop else end exists false foreign from full group "
      "having in index inner insert into is join key left like limit not null offset on or order "
      "outer primary references returning right rollback schema select set table then true truncate "
      "union unique update using values view when where with ",
      " bigint binary blob boolean char date decimal double float int integer numeric real smallint "
      "text time timestamp varchar ",
      PRESET_SQL },
    { " if then else elif fi case esac for select while until do done in function time coproc "
      "break continue return export readonly local declare typeset unset shift source alias eval "
      "exec exit read printf echo test true false ",
      " ",
      PRESET_HASH | PRESET_BACKTICK | PRESET_MULTILINE }
};

/**
 * @brief Matches a whole word to a list, ignoring ASCII-case in SQL.
 * @param words A static list with spaces around the edges, not NULL.
 * @param text The beginning of a word, not NULL.
 * @param length The length of the word in bytes.
 * @param fold A non-zero value includes ASCII-register insensitivity.
 * @return 1 if a whole word is matched, otherwise 0.
 */
static int preset_word(const char *words, const char *text, size_t length, int fold)
{
    const char *word = words;
    while (*word)
    {
        size_t i = 0;
        while (*word == ' ')
        {
            ++word;
        }
        while (i < length && word[i] && word[i] != ' ')
        {
            char c = text[i];
            if (fold && c >= 'A' && c <= 'Z')
            {
                c = (char)(c + ('a' - 'A'));
            }
            if (c != word[i])
            {
                break;
            }
            ++i;
        }
        if (i == length && (word[i] == ' ' || word[i] == 0))
        {
            return 1;
        }
        while (*word && *word != ' ')
        {
            ++word;
        }
    }
    return 0;
}

/**
 * @brief Finds a string with regular, triple, or double quotes.
 * @param text UTF-8 snapshot with a terminating NUL, not NULL.
 * @param length Length of the image in bytes.
 * @param start The position of the opening quote, less than length.
 * @param flags Features of PRESET_* language.
 * @param verbatim A non-zero value for a C# string prefixed with @.
 * @param raw A non-zero value disables backslash shielding.
 * @return End of line; the unfinished line is limited to a line of text or a picture.
 */
static size_t preset_string(
    const char *text, size_t length, size_t start, unsigned flags, int verbatim, int raw)
{
    char quote = text[start];
    size_t width = (flags & PRESET_TRIPLE) && length - start >= 3 && text[start + 1] == quote &&
                           text[start + 2] == quote
                       ? 3
                       : 1;
    size_t pos = start + width;
    while (pos < length)
    {
        if (text[pos] == quote && length - pos >= width &&
            (width == 1 || (text[pos + 1] == quote && text[pos + 2] == quote)))
        {
            pos += width;
            if (width == 1 && ((flags & PRESET_SQL) || verbatim) && pos < length &&
                text[pos] == quote)
            {
                ++pos;
                continue;
            }
            return pos;
        }
        if (width == 1 && quote != '`' && !verbatim && !(flags & (PRESET_SQL | PRESET_MULTILINE)) &&
            (text[pos] == '\n' || text[pos] == '\r'))
        {
            break;
        }
        if (text[pos] == '\\' && !verbatim && !raw && !(flags & PRESET_SQL) && pos + 1 < length)
        {
            ++pos;
        }
        ++pos;
    }
    return pos;
}

/**
 * @brief Finds string literals with Python prefixes and raw Rust literals.
 * @param language The current language.
 * @param text UTF-8 snapshot with zero, not NULL.
 * @param length Length of photo without zero.
 * @param start The start of the token, less than length.
 * @return End of the literal or start if no suitable prefix is available.
 */
static size_t preset_prefixed_string(tkui_code_language language,
                                     const char *text,
                                     size_t length,
                                     size_t start)
{
    size_t pos = start;
    if (language == TKUI_CODE_LANGUAGE_PYTHON)
    {
        while (pos < length && pos - start < 2 && strchr("rRbBuUfF", text[pos]))
        {
            ++pos;
        }
        if (pos > start && pos < length && (text[pos] == '\'' || text[pos] == '"'))
        {
            /* In the Python raw string, the slash still protects the next quote. */
            return preset_string(text, length, pos, PRESET_TRIPLE, 0, 0);
        }
    }
    else if (language == TKUI_CODE_LANGUAGE_RUST)
    {
        size_t hashes, content;
        if (text[pos] == 'b' || text[pos] == 'c')
        {
            ++pos;
        }
        if (pos >= length || text[pos] != 'r')
        {
            return start;
        }
        ++pos;
        hashes = pos;
        while (pos < length && text[pos] == '#')
        {
            ++pos;
        }
        hashes = pos - hashes;
        if (pos >= length || text[pos] != '"')
        {
            return start;
        }
        content = ++pos;
        /* The sequence # before the opening quote is repeated after the closing quote. */
        while (pos < length)
        {
            if (text[pos] == '"' && length - pos - 1 >= hashes &&
                memcmp(text + pos + 1, text + content - hashes - 1, hashes) == 0)
            {
                return pos + hashes + 1;
            }
            ++pos;
        }
        return length;
    }
    return start;
}

/**
 * @brief Decomposes the snapshot by the selected scheme without changing the global state.
 * @param language The index of the finished language is checked.
 * @param text Unchangeable UTF-8 with zero, not NULL.
 * @param length The number of non-zero bytes.
 * @param emit Receiver of ordered ranges, not NULL.
 * @param sink Borrowing context emit, let's say NULL.
 * @return 1 on success, 0 on failure emit.
 */
static int parse_preset(tkui_code_language language,
                        const char *text,
                        size_t length,
                        tkui_code_emit_fn emit,
                        void *sink)
{
    const language_preset *preset = &language_presets[language];
    unsigned flags = preset->flags;
    size_t pos = 0;
    while (pos < length)
    {
        tkui_code_span token = { pos, pos + 1, TKUI_CODE_TOKEN_PLAIN };
        char c = text[pos];
        char next = text[pos + 1];
        int verbatim = (flags & PRESET_VERBATIM) && c == '@' && next == '"';
        size_t prefixed = preset_prefixed_string(language, text, length, pos);
        if (language == TKUI_CODE_LANGUAGE_C || language == TKUI_CODE_LANGUAGE_CPP)
        {
            token = next_token(text, length, pos);
            if (language == TKUI_CODE_LANGUAGE_C && letter(c) &&
                token.kind != TKUI_CODE_TOKEN_STRING)
            {
                size_t size = token.end - token.start;
                token.kind = preset_word(preset->types, text + pos, size, 0) ? TKUI_CODE_TOKEN_TYPE
                             : preset_word(preset->keywords, text + pos, size, 0)
                                 ? TKUI_CODE_TOKEN_KEYWORD
                                 : TKUI_CODE_TOKEN_PLAIN;
            }
        }
        else if (prefixed != pos)
        {
            token.kind = TKUI_CODE_TOKEN_STRING;
            token.end = prefixed;
        }
        else if (((flags & PRESET_SLASH) && c == '/' && next == '/') ||
                 ((flags & PRESET_HASH) && c == '#') ||
                 ((flags & PRESET_SQL) && c == '-' && next == '-'))
        {
            token.kind = TKUI_CODE_TOKEN_COMMENT;
            while (token.end < length && text[token.end] != '\n' && text[token.end] != '\r')
            {
                ++token.end;
            }
        }
        else if ((flags & (PRESET_SLASH | PRESET_SQL)) && c == '/' && next == '*')
        {
            size_t depth = 1;
            token.kind = TKUI_CODE_TOKEN_COMMENT;
            token.end = pos + 2;
            while (token.end < length && depth)
            {
                if (text[token.end] == '*' && text[token.end + 1] == '/')
                {
                    --depth;
                    token.end += 2;
                }
                else if ((flags & PRESET_NESTED) && text[token.end] == '/' &&
                         text[token.end + 1] == '*')
                {
                    ++depth;
                    token.end += 2;
                }
                else
                {
                    ++token.end;
                }
            }
        }
        else if (c == '\'' || c == '"' || ((flags & PRESET_BACKTICK) && c == '`') || verbatim)
        {
            /* The Rust apostrophe opens lifetime if there is no closing quotation marks after the name. */
            if (language == TKUI_CODE_LANGUAGE_RUST && c == '\'' && letter(next))
            {
                while (token.end < length && (letter(text[token.end]) || digit(text[token.end])))
                {
                    ++token.end;
                }
                if (text[token.end] == '\'')
                {
                    ++token.end;
                    token.kind = TKUI_CODE_TOKEN_STRING;
                }
            }
            else
            {
                token.kind = TKUI_CODE_TOKEN_STRING;
                int raw = (language == TKUI_CODE_LANGUAGE_GO && c == '`') ||
                          (language == TKUI_CODE_LANGUAGE_BASH && c == '\'') ||
                          (language == TKUI_CODE_LANGUAGE_KOTLIN && length - pos >= 3 &&
                           memcmp(text + pos, "\"\"\"", 3) == 0);
                token.end =
                    preset_string(text, length, pos + (verbatim ? 1 : 0), flags, verbatim, raw);
            }
        }
        else if (letter(c) ||
                 ((language == TKUI_CODE_LANGUAGE_JAVASCRIPT ||
                   language == TKUI_CODE_LANGUAGE_TYPESCRIPT ||
                   language == TKUI_CODE_LANGUAGE_PHP || language == TKUI_CODE_LANGUAGE_BASH) &&
                  c == '$'))
        {
            while (token.end < length &&
                   (letter(text[token.end]) || digit(text[token.end]) || text[token.end] == '$'))
            {
                ++token.end;
            }
            token.kind =
                preset_word(preset->types, text + pos, token.end - pos, flags & PRESET_SQL)
                    ? TKUI_CODE_TOKEN_TYPE
                : preset_word(preset->keywords, text + pos, token.end - pos, flags & PRESET_SQL)
                    ? TKUI_CODE_TOKEN_KEYWORD
                    : TKUI_CODE_TOKEN_PLAIN;
        }
        else if (digit(c) || (c == '.' && digit(next)))
        {
            token.kind = TKUI_CODE_TOKEN_NUMBER;
            while (token.end < length &&
                   (letter(text[token.end]) || digit(text[token.end]) || text[token.end] == '.' ||
                    ((text[token.end] == '+' || text[token.end] == '-') &&
                     strchr("eEpP", text[token.end - 1]))))
            {
                ++token.end;
            }
        }
        else if (strchr("(){}[]<>=!+-/*%&|^~?:;,.@$", c))
        {
            token.kind = TKUI_CODE_TOKEN_OPERATOR;
        }
        if (token.kind != TKUI_CODE_TOKEN_PLAIN && !emit(sink, token))
        {
            return 0;
        }
        pos = token.end;
    }
    return 1;
}

/**
 * @brief Specifies the schema adapter with the tkui_code_parse_fn contract.
 * @param name The name of the internal callback.
 * @param language The language constant.
 * @return Returns nothing; declares a function without a state.
 */
#define DEFINE_PRESET(name, language)                                                              \
    /** @brief Decomposes the entire image with a ready-made scheme. \
     * @param user Not used, say NULL, ownership is not passed. \
     * @param text Borrowed UTF-8 with zero, not NULL. \
     * @param length Size of text in non-zero bytes. \
     * @param edit Not used: the parse is always complete, let's say NULL. \
     * @param emit Token receiver, not NULL. \
     * @param sink The emit context at the call time, let's say NULL. \
     * @return 1 for success, 0 for receiver failure. */                            \
    static int name(void *user,                                                                    \
                    const char *text,                                                              \
                    size_t length,                                                                 \
                    const tkui_code_parse_edit *edit,                                              \
                    tkui_code_emit_fn emit,                                                        \
                    void *sink)                                                                    \
    {                                                                                              \
        (void)user;                                                                                \
        (void)edit;                                                                                \
        return parse_preset(language, text, length, emit, sink);                                   \
    }

DEFINE_PRESET(parse_c, TKUI_CODE_LANGUAGE_C)
DEFINE_PRESET(parse_cpp, TKUI_CODE_LANGUAGE_CPP)
DEFINE_PRESET(parse_python, TKUI_CODE_LANGUAGE_PYTHON)
DEFINE_PRESET(parse_javascript, TKUI_CODE_LANGUAGE_JAVASCRIPT)
DEFINE_PRESET(parse_typescript, TKUI_CODE_LANGUAGE_TYPESCRIPT)
DEFINE_PRESET(parse_java, TKUI_CODE_LANGUAGE_JAVA)
DEFINE_PRESET(parse_csharp, TKUI_CODE_LANGUAGE_CSHARP)
DEFINE_PRESET(parse_go, TKUI_CODE_LANGUAGE_GO)
DEFINE_PRESET(parse_rust, TKUI_CODE_LANGUAGE_RUST)
DEFINE_PRESET(parse_php, TKUI_CODE_LANGUAGE_PHP)
DEFINE_PRESET(parse_swift, TKUI_CODE_LANGUAGE_SWIFT)
DEFINE_PRESET(parse_kotlin, TKUI_CODE_LANGUAGE_KOTLIN)
DEFINE_PRESET(parse_ruby, TKUI_CODE_LANGUAGE_RUBY)
DEFINE_PRESET(parse_sql, TKUI_CODE_LANGUAGE_SQL)
DEFINE_PRESET(parse_bash, TKUI_CODE_LANGUAGE_BASH)
#undef DEFINE_PRESET

/* The public contract is described in tkui_code_syntax.h. */
tkui_code_parse_fn tkui_code_syntax_preset(tkui_code_language language)
{
    static const tkui_code_parse_fn parsers[TKUI_CODE_LANGUAGE_COUNT] = {
        parse_c,     parse_cpp,    parse_python, parse_javascript, parse_typescript,
        parse_java,  parse_csharp, parse_go,     parse_rust,       parse_php,
        parse_swift, parse_kotlin, parse_ruby,   parse_sql,        parse_bash
    };
    if (language < 0 || language >= TKUI_CODE_LANGUAGE_COUNT)
    {
        return NULL;
    }
    return parsers[language];
}

/**
 * @brief Selects the input rules without changing the indentation policies and the global autopair flag.
 * @param language Available default language from TKUI_CODE_LANGUAGE_*.
 * @param result Required output with static pointers, not NULL.
 * @return OK or ARGUMENT; error calls save output.
 */
tkui_status tkui_code_editing_rules_preset(tkui_code_language language,
                                           tkui_code_editing_rules *result)
{
    static const tkui_code_auto_pair with_backtick[] = {
        { '(', ')' }, { '[', ']' }, { '{', '}' }, { '\'', '\'' }, { '"', '"' }, { '`', '`' }
    };
    static const tkui_code_auto_pair without_apostrophe[] = {
        { '(', ')' }, { '[', ']' }, { '{', '}' }, { '"', '"' }
    };
    static const tkui_code_auto_pair sql_pairs[] = { { '(', ')' }, { '\'', '\'' }, { '"', '"' } };
    tkui_code_editing_rules rules;
    if (!result || language < 0 || language >= TKUI_CODE_LANGUAGE_COUNT)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    tkui_code_editing_rules_init(&rules);
    switch (language)
    {
        case TKUI_CODE_LANGUAGE_PYTHON:
        case TKUI_CODE_LANGUAGE_RUBY:
        case TKUI_CODE_LANGUAGE_BASH:
            rules.line_comment = "#";
            rules.block_comment_start = NULL;
            rules.block_comment_end = NULL;
            break;
        case TKUI_CODE_LANGUAGE_SQL:
            rules.line_comment = "--";
            rules.auto_pairs = sql_pairs;
            rules.auto_pair_count = sizeof(sql_pairs) / sizeof(sql_pairs[0]);
            break;
        default:
            break;
    }
    if (language == TKUI_CODE_LANGUAGE_JAVASCRIPT || language == TKUI_CODE_LANGUAGE_TYPESCRIPT ||
        language == TKUI_CODE_LANGUAGE_GO || language == TKUI_CODE_LANGUAGE_BASH)
    {
        rules.auto_pairs = with_backtick;
        rules.auto_pair_count = sizeof(with_backtick) / sizeof(with_backtick[0]);
    }
    else if (language == TKUI_CODE_LANGUAGE_RUST || language == TKUI_CODE_LANGUAGE_SWIFT)
    {
        /* In Rust, the apostrophe starts lifetime, in Swift it is not a quotation mark of a literal. */
        rules.auto_pairs = without_apostrophe;
        rules.auto_pair_count = sizeof(without_apostrophe) / sizeof(without_apostrophe[0]);
    }
    *result = rules;
    return TKUI_OK;
}

/**
 * @brief Finds the first stored token ending in byte.
 * @param old Previous result, not NULL.
 * @param byte Absolute displacement.
 * @return The index or count for the last range.
 */
static size_t first_span(const syntax_result *old, size_t byte)
{
    size_t lo = 0, hi = old->count;
    while (lo < hi)
    {
        size_t mid = lo + (hi - lo) / 2;
        if (old->spans[mid].end <= byte)
        {
            lo = mid + 1;
        }
        else
        {
            hi = mid;
        }
    }
    return lo;
}

/**
 * @brief Rearranges from safe start to restore the previous token limit.
 * @param out New result with current text, not NULL.
 * @param old Previous successful result or NULL.
 * @param edit Bypass changes or NULL for full parsing.
 * @return 1 for success, 0 for memory shortage.
 */
static int parse_builtin(syntax_result *out,
                         const syntax_result *old,
                         const tkui_code_parse_edit *edit)
{
    size_t pos = 0, i;
    if (old && edit)
    {
        size_t first;
        pos = edit->start;
        /* Inserting after the last character can extend the lexem, including the string translation. */
        if (pos)
        {
            --pos;
        }
        while (pos && out->text[pos - 1] != '\n')
        {
            --pos;
        }
        first = first_span(old, pos);
        if (first < old->count && old->spans[first].start < pos)
        {
            pos = old->spans[first].start;
        }
        for (i = 0; i < first; ++i)
        {
            if (!append_span(out, old->spans[i]))
            {
                return 0;
            }
        }
    }
    while (pos < out->length)
    {
        tkui_code_span token = next_token(out->text, out->length, pos);
        if (old && edit && pos >= edit->new_end && token.kind != TKUI_CODE_TOKEN_PLAIN)
        {
            size_t old_pos = edit->old_end + (pos - edit->new_end);
            size_t index = first_span(old, old_pos);
            if (index < old->count && old->spans[index].start == old_pos &&
                old->spans[index].kind == token.kind &&
                old->spans[index].end - old_pos == token.end - pos)
            {
                for (i = index; i < old->count; ++i)
                {
                    token = old->spans[i];
                    token.start = edit->new_end + (token.start - edit->old_end);
                    token.end = edit->new_end + (token.end - edit->old_end);
                    if (!append_span(out, token))
                    {
                        return 0;
                    }
                }
                return 1;
            }
        }
        if (token.kind != TKUI_CODE_TOKEN_PLAIN && !append_span(out, token))
        {
            return 0;
        }
        pos = token.end;
    }
    return 1;
}

/**
 * @brief Calculates the Tree-sitter coordinates by the string prefix.
 * @param text A valid snapshot with length available bytes.
 * @param length The length of the prefix in bytes.
 * @return Null row and byte column according to Tree-sitter rules.
 */
static tkui_code_point point_at(const char *text, size_t length)
{
    tkui_code_point point = { 0, 0 };
    size_t i;
    for (i = 0; i < length; ++i)
    {
        if (text[i] == '\n')
        {
            ++point.row;
            point.column = 0;
        }
        else
        {
            ++point.column;
        }
    }
    return point;
}

/**
 * @brief Apply the queue to its own background stream buffer.
 * @param jobs Invariant non-empty queue, initial sizes agreed with text.
 * @param text The owner pointer to the snapshot or NULL.
 * @param length The current size of the snapshot in bytes; SIZE_MAX means a base loss.
 * @param capacity The selected size text with zero.
 * @param edit Mandatory bypass of all queue shifts.
 * @param points Whether the external parser needs coordinates.
 * @return 1 for success, 0 for loss of base; recovery requires a full snapshot.
 */
static int apply_jobs(syntax_job *jobs,
                      char **text,
                      size_t *length,
                      size_t *capacity,
                      tkui_code_parse_edit *edit,
                      int points)
{
    syntax_job *job;
    size_t prefix = *length, suffix = *length, old_length = *length;
    for (job = jobs; job; job = job->next)
    {
        size_t tail = job->length - job->new_end;
        if (job->start < prefix)
        {
            prefix = job->start;
        }
        if (tail < suffix)
        {
            suffix = tail;
        }
    }
    if (!jobs->reset)
    {
        if (old_length == SIZE_MAX || prefix > old_length || suffix > old_length - prefix)
        {
            return 0;
        }
        edit->start = prefix;
        edit->old_end = old_length - suffix;
        if (points)
        {
            edit->start_point = point_at(*text, prefix);
            edit->old_end_point = point_at(*text, edit->old_end);
        }
    }
    for (job = jobs; job; job = job->next)
    {
        if (job->length >= *capacity)
        {
            size_t needed = job->length + 1;
            size_t growth = needed / 2;
            size_t next = growth > SIZE_MAX - needed ? needed : needed + growth;
            char *allocated = (char *)realloc(*text, next);
            if (!allocated)
            {
                return 0;
            }
            *text = allocated;
            *capacity = next;
        }
        if (!job->reset)
        {
            memmove(*text + job->new_end, *text + job->old_end, job->length - job->new_end);
        }
        memcpy(*text + job->start, job->bytes, job->new_end - job->start);
        (*text)[job->length] = 0;
        *length = job->length;
    }
    if (!jobs->reset)
    {
        edit->new_end = *length - suffix;
        if (points)
        {
            edit->new_end_point = point_at(*text, edit->new_end);
        }
    }
    return 1;
}

/**
 * @brief Releases a disconnected queue of changes.
 * @param jobs The beginning of the string or NULL.
 * @return Returns nothing; releases each node.
 */
static void free_jobs(syntax_job *jobs)
{
    while (jobs)
    {
        syntax_job *next = jobs->next;
        free(jobs);
        jobs = next;
    }
}

/**
 * @brief Waits for changes and publishes results only for the current queue.
 * @param opaque A service that is live until the stream is complete.
 * @return 0 after a stop request.
 */
static int SDLCALL worker_main(void *opaque)
{
    tkui_code_syntax *syntax = (tkui_code_syntax *)opaque;
    syntax_result *previous = NULL;
    char *text = NULL;
    size_t length = SIZE_MAX, capacity = 0;
    SDL_LockMutex(syntax->mutex);
    while (!syntax->stopping)
    {
        syntax_job *jobs;
        syntax_result *out;
        tkui_code_parse_edit edit = { 0 };
        uint64_t revision;
        int ok;
        if (!syntax->head)
        {
            SDL_WaitCondition(syntax->changed, syntax->mutex);
            continue;
        }
        jobs = syntax->head;
        revision = syntax->tail->revision;
        syntax->head = NULL;
        syntax->tail = NULL;
        SDL_UnlockMutex(syntax->mutex);
        ok = apply_jobs(jobs, &text, &length, &capacity, &edit, syntax->parser != NULL);
        if (!ok)
        {
            length = SIZE_MAX;
        }
        out = ok ? (syntax_result *)calloc(1, sizeof(*out)) : NULL;
        if (out)
        {
            const tkui_code_parse_edit *change = previous && !jobs->reset ? &edit : NULL;
            SDL_SetAtomicInt(&out->refs, 1);
            out->text = text;
            out->length = length;
            ok = syntax->parser
                     ? syntax->parser(syntax->user, text, length, change, append_span, out)
                     : parse_builtin(out, previous, change);
            out->text = NULL;
            if (!ok || out->failed)
            {
                result_release(out);
                out = NULL;
            }
        }
        free_jobs(jobs);
        result_release(previous);
        previous = out;
        SDL_LockMutex(syntax->mutex);
        if (!syntax->head)
        {
            result_release(syntax->ready);
            syntax->ready = out;
            if (out)
            {
                SDL_AtomicIncRef(&out->refs);
            }
            syntax->completed = revision;
            syntax->done = 1;
            syntax->failed = !out;
        }
    }
    SDL_UnlockMutex(syntax->mutex);
    result_release(previous);
    free(text);
    return 0;
}

/* Public function contracts are listed in tkui_code_syntax.h. */
tkui_code_syntax *tkui_code_syntax_create(tkui_code_parse_fn parser, void *user)
{
    tkui_code_syntax *syntax = (tkui_code_syntax *)calloc(1, sizeof(*syntax));
    if (!syntax)
    {
        return NULL;
    }
    syntax->parser = parser;
    syntax->user = user;
    syntax->mutex = SDL_CreateMutex();
    syntax->changed = SDL_CreateCondition();
    if (syntax->mutex && syntax->changed)
    {
        syntax->thread = SDL_CreateThread(worker_main, "tkui-code-parser", syntax);
    }
    if (!syntax->thread)
    {
        tkui_code_syntax_destroy(syntax);
        return NULL;
    }
    return syntax;
}

/* The copy and error contract is listed in tkui_code_syntax.h. */
tkui_status tkui_code_syntax_create_rules(const tkui_code_syntax_rule *rules,
                                          size_t count,
                                          tkui_code_syntax **syntax)
{
    void *context;
    tkui_status status;
    if (!syntax)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *syntax = NULL;
    status = tkui_code_rules_copy(rules, count, &context);
    if (status != TKUI_OK)
    {
        return status;
    }
    *syntax = tkui_code_syntax_create(tkui_code_rules_parse, context);
    if (!*syntax)
    {
        tkui_code_rules_destroy(context);
        return TKUI_ERROR_MEMORY;
    }
    (*syntax)->destroy_user = tkui_code_rules_destroy;
    return TKUI_OK;
}

void tkui_code_syntax_destroy(tkui_code_syntax *syntax)
{
    if (syntax)
    {
        if (syntax->thread)
        {
            SDL_LockMutex(syntax->mutex);
            syntax->stopping = 1;
            SDL_SignalCondition(syntax->changed);
            SDL_UnlockMutex(syntax->mutex);
            SDL_WaitThread(syntax->thread, NULL);
        }
        free_jobs(syntax->head);
        result_release(syntax->ready);
        result_release(syntax->display);
        if (syntax->destroy_user)
        {
            syntax->destroy_user(syntax->user);
        }
        SDL_DestroyCondition(syntax->changed);
        SDL_DestroyMutex(syntax->mutex);
        free(syntax);
    }
}

int tkui_code_syntax_submit(tkui_code_syntax *syntax, const tkui_code_document *document)
{
    syntax_job *job;
    size_t length, start = 0, old_end = 0, new_end, bytes;
    uint64_t revision;
    int delta;
    if (!syntax || !document)
    {
        return 0;
    }
    length = tkui_code_document_length(document);
    revision = tkui_code_document_revision(document);
    new_end = length;
    SDL_LockMutex(syntax->mutex);
    if (syntax->document == document && syntax->submitted == revision && !syntax->failed)
    {
        SDL_UnlockMutex(syntax->mutex);
        return 1;
    }
    delta = syntax->document == document && syntax->submitted + 1 == revision && !syntax->failed &&
            tkui_code_document_change(document, &start, &old_end, &new_end);
    SDL_UnlockMutex(syntax->mutex);
    if (!delta)
    {
        start = 0;
        old_end = 0;
        new_end = length;
    }
    bytes = new_end - start;
    if (length == SIZE_MAX || bytes > SIZE_MAX - sizeof(*job))
    {
        return 0;
    }
    job = (syntax_job *)malloc(sizeof(*job) + bytes);
    if (!job || tkui_code_document_read(document, start, job->bytes, bytes) != bytes)
    {
        free(job);
        return 0;
    }
    job->next = NULL;
    job->length = length;
    job->start = start;
    job->new_end = new_end;
    job->old_end = old_end;
    job->reset = !delta;
    job->revision = revision;
    SDL_LockMutex(syntax->mutex);
    if (!delta)
    {
        free_jobs(syntax->head);
        syntax->head = NULL;
        syntax->tail = NULL;
    }
    if (syntax->tail)
    {
        syntax->tail->next = job;
    }
    else
    {
        syntax->head = job;
    }
    syntax->tail = job;
    syntax->document = document;
    syntax->submitted = revision;
    syntax->done = 0;
    syntax->failed = 0;
    SDL_SignalCondition(syntax->changed);
    SDL_UnlockMutex(syntax->mutex);
    return 1;
}

int tkui_code_syntax_poll(tkui_code_syntax *syntax,
                          uint64_t revision,
                          const tkui_code_span **spans,
                          size_t *count)
{
    int status = -1;
    if (!syntax || !spans || !count)
    {
        return -1;
    }
    *spans = NULL;
    *count = 0;
    SDL_LockMutex(syntax->mutex);
    if (syntax->document && syntax->submitted == revision)
    {
        status = 0;
        if (syntax->done && syntax->completed == revision)
        {
            status = syntax->failed ? -1 : 1;
            if (syntax->ready && syntax->ready != syntax->display)
            {
                result_release(syntax->display);
                syntax->display = syntax->ready;
                SDL_AtomicIncRef(&syntax->display->refs);
            }
            if (status == 1)
            {
                *spans = syntax->display->spans;
                *count = syntax->display->count;
            }
        }
    }
    SDL_UnlockMutex(syntax->mutex);
    return status;
}
