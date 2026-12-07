/** @file test_code_syntax.c @brief Backlighting, parser offsets and transactional RegEx. */
#include "tactik/tkui_code_syntax.h"
#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_timer.h>
#include <stdio.h>
#include <string.h>

/**
 * @brief Waiting for a published version or parse error.
 * @param worker Live service.
 * @param d The document version that has just been uploaded.
 * @param spans Stable list exit.
 * @param count Output list length.
 * @return Code poll, 0 if timeout exceeds.
 */
static int wait_result(tkui_code_syntax *worker,
                       tkui_code_document *d,
                       const tkui_code_span **spans,
                       size_t *count)
{
    Uint64 start = SDL_GetTicks();
    int status;
    do
    {
        status = tkui_code_syntax_poll(worker, tkui_code_document_revision(d), spans, count);
        if (status)
        {
            return status;
        }
        SDL_Delay(1);
    }
    while (SDL_GetTicks() - start < 5000);
    return 0;
}

/**
 * @brief Finds a token by style and both borders.
 * @param spans The resulting list is either NULL at count=0.
 * @param count The number of tokens.
 * @param kind Expected style.
 * @param start The expected start in bytes.
 * @param end The expected end in bytes.
 * @return 1 if exact range, otherwise 0.
 */
static int has_span(
    const tkui_code_span *spans, size_t count, tkui_code_token_kind kind, size_t start, size_t end)
{
    size_t i;
    for (i = 0; i < count; ++i)
    {
        if (spans[i].start == start && spans[i].end == end && spans[i].kind == kind)
        {
            return 1;
        }
    }
    return 0;
}

/**
 * @brief Checks C/C++ lexical and context change of multiline comment.
 * @return 1 on success, otherwise 0.
 */
static int builtin_syntax(void)
{
    const char text[] = "int x;\r\n/* hi\r\n there */ return R\"t(\" // )t\";";
    const char *comment = strstr(text, "/*"), *close = strstr(text, "*/");
    const char *keyword = strstr(text, "return"), *raw = strstr(text, "R\"");
    tkui_code_document *d = NULL;
    tkui_code_syntax *worker = tkui_code_syntax_create(NULL, NULL);
    const tkui_code_span *spans = NULL;
    size_t count = 0, pos = (size_t)(close - text);
    int ok = worker && tkui_code_document_create(text, &d) == TKUI_OK &&
             tkui_code_syntax_submit(worker, d) && wait_result(worker, d, &spans, &count) == 1 &&
             has_span(spans, count, TKUI_CODE_TOKEN_TYPE, 0, 3) &&
             has_span(spans, count, TKUI_CODE_TOKEN_COMMENT, (size_t)(comment - text), pos + 2) &&
             has_span(spans,
                      count,
                      TKUI_CODE_TOKEN_KEYWORD,
                      (size_t)(keyword - text),
                      (size_t)(keyword - text) + 6) &&
             has_span(spans, count, TKUI_CODE_TOKEN_STRING, (size_t)(raw - text), strlen(text) - 1);
    if (ok)
    {
        ok = tkui_code_document_replace(d, pos, pos + 2, "") == TKUI_OK &&
             tkui_code_syntax_submit(worker, d) && wait_result(worker, d, &spans, &count) == 1 &&
             has_span(
                 spans, count, TKUI_CODE_TOKEN_COMMENT, (size_t)(comment - text), strlen(text) - 2);
    }
    tkui_code_syntax_destroy(worker);
    tkui_code_document_destroy(d);
    return ok;
}

/**
 * @brief Checks extended directives, raw UTF-8 literals, and C++ numeric forms.
 * @return 1 if the ranges before and after the continuation break are exactly colored, otherwise 0.
 */
static int cpp_tokens(void)
{
    static const char text[] = "#define VALUE \\\r\n"
                               "  (1 + 2)\r\n"
                               "auto s = u8R\"tag(// else\r\n\"/*)tag\";\r\n"
                               "auto n = 0x1.fp+3 + 0b101'101u + .25e-3f;\n";

    static const struct
    {
        const char *literal;
        tkui_code_token_kind kind;
    } cases[] = { { "#define VALUE \\\r\n  (1 + 2)", TKUI_CODE_TOKEN_DIRECTIVE },
                  { "u8R\"tag(// else\r\n\"/*)tag\"", TKUI_CODE_TOKEN_STRING },
                  { "0x1.fp+3", TKUI_CODE_TOKEN_NUMBER },
                  { "0b101'101u", TKUI_CODE_TOKEN_NUMBER },
                  { ".25e-3f", TKUI_CODE_TOKEN_NUMBER } };

    tkui_code_document *d = NULL;
    tkui_code_syntax *worker = tkui_code_syntax_create(NULL, NULL);
    const tkui_code_span *spans = NULL;
    size_t i, count = 0;
    size_t slash = (size_t)(strchr(text, '\\') - text);
    size_t number = (size_t)(strstr(text, "(1") - text);
    int ok = worker && tkui_code_document_create(text, &d) == TKUI_OK &&
             tkui_code_syntax_submit(worker, d) && wait_result(worker, d, &spans, &count) == 1;
    for (i = 0; ok && i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        size_t start = (size_t)(strstr(text, cases[i].literal) - text);
        ok = has_span(spans, count, cases[i].kind, start, start + strlen(cases[i].literal));
    }
    if (ok)
    {
        ok = tkui_code_document_replace(d, slash, slash + 1, "") == TKUI_OK &&
             tkui_code_syntax_submit(worker, d) && wait_result(worker, d, &spans, &count) == 1 &&
             has_span(spans, count, TKUI_CODE_TOKEN_DIRECTIVE, 0, slash) &&
             has_span(spans, count, TKUI_CODE_TOKEN_NUMBER, number, number + 1);
    }
    tkui_code_syntax_destroy(worker);
    tkui_code_document_destroy(d);
    return ok;
}

/**
 * @brief Checks all finished schemes through real background queue and re-editing.
 * @return 1 if the ranges are accurate and the unknown languages are correctly handled, otherwise 0.
 */
static int language_schemes(void)
{
    static const struct
    {
        const char *keyword;
        const char *type;
        const char *string;
        const char *comment;
    } cases[TKUI_CODE_LANGUAGE_COUNT] = {
        { "return", "int", "\"текст\"", "// comment" },
        { "constexpr", "bool", "R\"tag(// текст)tag\"", "/* comment */" },
        { "def", "str", "\"\"\"текст\n# string\"\"\"", "# comment" },
        { "const", "Number", "`текст\n// string`", "// comment" },
        { "interface", "number", "`текст`", "/* comment */" },
        { "class", "boolean", "\"\"\"текст\n// string\"\"\"", "// comment" },
        { "namespace", "string", "@\"текст\"\"\n// string\"", "// comment" },
        { "func", "uint64", "`текст\n// string`", "// comment" },
        { "fn", "u64", "\"текст\"", "/* outer /* inner */ tail */" },
        { "echo", "string", "'текст'", "# comment" },
        { "guard", "String", "\"\"\"текст\n// string\"\"\"", "/* a /* b */ c */" },
        { "fun", "String", "\"\"\"текст\n// string\"\"\"", "/* a /* b */ c */" },
        { "unless", "Integer", "'текст'", "# comment" },
        { "SeLeCt", "VARCHAR", "'текст''\n-- string'", "-- comment" },
        { "then", "", "\"текст\"", "# comment" }
    };

    size_t i;
    if (tkui_code_syntax_preset((tkui_code_language)-1) ||
        tkui_code_syntax_preset(TKUI_CODE_LANGUAGE_COUNT))
    {
        return 0;
    }
    for (i = 0; i < TKUI_CODE_LANGUAGE_COUNT; ++i)
    {
        char text[512];
        tkui_code_document *d = NULL;
        tkui_code_parse_fn parser = tkui_code_syntax_preset((tkui_code_language)i);
        tkui_code_syntax *worker = parser ? tkui_code_syntax_create(parser, NULL) : NULL;
        const tkui_code_span *spans = NULL;
        size_t count = 0, pass;
        size_t type_start = strlen(cases[i].keyword) + 1;
        size_t string_start = type_start + strlen(cases[i].type) + 1;
        size_t number_start = string_start + strlen(cases[i].string) + 1;
        size_t comment_start = number_start + 5;
        int ok;
        snprintf(text,
                 sizeof(text),
                 "%s %s %s 12.5 %s\r\n",
                 cases[i].keyword,
                 cases[i].type,
                 cases[i].string,
                 cases[i].comment);
        ok = worker && tkui_code_document_create(text, &d) == TKUI_OK;
        for (pass = 0; ok && pass < 2; ++pass)
        {
            size_t shift = pass ? 2 : 0;
            ok = tkui_code_syntax_submit(worker, d) &&
                 wait_result(worker, d, &spans, &count) == 1 &&
                 has_span(spans,
                          count,
                          TKUI_CODE_TOKEN_KEYWORD,
                          shift,
                          shift + strlen(cases[i].keyword)) &&
                 (!*cases[i].type || has_span(spans,
                                              count,
                                              TKUI_CODE_TOKEN_TYPE,
                                              shift + type_start,
                                              shift + type_start + strlen(cases[i].type))) &&
                 has_span(spans,
                          count,
                          TKUI_CODE_TOKEN_STRING,
                          shift + string_start,
                          shift + string_start + strlen(cases[i].string)) &&
                 has_span(spans,
                          count,
                          TKUI_CODE_TOKEN_NUMBER,
                          shift + number_start,
                          shift + number_start + 4) &&
                 has_span(spans,
                          count,
                          TKUI_CODE_TOKEN_COMMENT,
                          shift + comment_start,
                          shift + comment_start + strlen(cases[i].comment));
            if (ok && !pass)
            {
                ok = tkui_code_document_replace(d, 0, 0, "\r\n") == TKUI_OK;
            }
        }
        tkui_code_syntax_destroy(worker);
        tkui_code_document_destroy(d);
        if (!ok)
        {
            fprintf(stderr, "language preset %zu\n", i);
            return 0;
        }
    }
    return 1;
}

/** @brief Limited receiver for contract verification and failures of ready parser. */
typedef struct preset_sink
{
    tkui_code_span spans[128];
    size_t count, length;
    int reject;
} preset_sink;

/**
 * @brief Checks the boundaries and order of issued tokens without background flow.
 * @param context Borrowed preset_sink, not NULL.
 * @param span The token to verify.
 * @return 1 after retention, 0 for breach of contract or requested cancellation.
 */
static int collect_preset(void *context, tkui_code_span span)
{
    preset_sink *sink = (preset_sink *)context;
    if (sink->reject || sink->count == 128 || span.start >= span.end || span.end > sink->length ||
        span.kind <= TKUI_CODE_TOKEN_PLAIN || span.kind >= TKUI_CODE_TOKEN_COUNT ||
        (sink->count && sink->spans[sink->count - 1].end > span.start))
    {
        return 0;
    }
    sink->spans[sink->count++] = span;
    return 1;
}

/**
 * @brief Checks for special strings, snapshot fragments, blank text, and receiver failure.
 * @return 1 if all schemes successfully comply with contracts, otherwise 0.
 */
static int preset_boundaries(void)
{
    static const struct
    {
        tkui_code_language language;
        const char *literal;
    } literals[] = { { TKUI_CODE_LANGUAGE_PYTHON, "rf\"\"\"text\n# not a comment\"\"\"" },
                     { TKUI_CODE_LANGUAGE_PYTHON, "r\"a\\\"b\"" },
                     { TKUI_CODE_LANGUAGE_GO, "`a\\`" },
                     { TKUI_CODE_LANGUAGE_RUST, "br##\"a\"# // text\n\"##" },
                     { TKUI_CODE_LANGUAGE_RUST, "r\"a\"" },
                     { TKUI_CODE_LANGUAGE_BASH, "'a\\'" },
                     { TKUI_CODE_LANGUAGE_BASH, "'a\n# text'" },
                     { TKUI_CODE_LANGUAGE_RUBY, "\"a\n# text\"" },
                     { TKUI_CODE_LANGUAGE_PHP, "'a\n// text'" },
                     { TKUI_CODE_LANGUAGE_RUST, "\"a\n// text\"" },
                     { TKUI_CODE_LANGUAGE_KOTLIN, "\"\"\"a\\\"\"\"" },
                     { TKUI_CODE_LANGUAGE_CSHARP, "@\"a\"\"b\"" },
                     { TKUI_CODE_LANGUAGE_SQL, "'a''b'" } };

    const char *sample = "name 1.5e-2 'x' \"text\" /* outer /* inner */ tail */ # hash\n";
    size_t language, i;
    for (i = 0; i < sizeof(literals) / sizeof(literals[0]); ++i)
    {
        preset_sink sink = { 0 };
        tkui_code_parse_fn parser = tkui_code_syntax_preset(literals[i].language);
        sink.length = strlen(literals[i].literal);
        if (!parser(NULL, literals[i].literal, sink.length, NULL, collect_preset, &sink) ||
            sink.count != 1 ||
            !has_span(sink.spans, sink.count, TKUI_CODE_TOKEN_STRING, 0, sink.length))
        {
            fprintf(stderr, "preset literal %zu\n", i);
            return 0;
        }
    }
    for (language = 0; language < TKUI_CODE_LANGUAGE_COUNT; ++language)
    {
        tkui_code_parse_fn parser = tkui_code_syntax_preset((tkui_code_language)language);
        for (i = 0; i <= strlen(sample); ++i)
        {
            char truncated[128];
            preset_sink sink = { 0 };
            memcpy(truncated, sample, i);
            truncated[i] = 0;
            sink.length = i;
            if (!parser(NULL, truncated, i, NULL, collect_preset, &sink))
            {
                return 0;
            }
        }
        {
            preset_sink sink = { 0 };
            sink.length = 1;
            sink.reject = 1;
            if (parser(NULL, "1", 1, NULL, collect_preset, &sink))
            {
                return 0;
            }
        }
    }
    return 1;
}

/**
 * @brief Checks custom rules, priority, Unicode, copying and editing areas.
 * @return 1 if the tokens are correct and recounted, otherwise 0.
 */
static int custom_rules(void)
{
    char keyword[] = "when";
    char open[] = "/*";
    char close[] = "*/";
    tkui_code_syntax_rule rules[] = {
        { TKUI_CODE_SYNTAX_WORD,
          TKUI_CODE_TOKEN_KEYWORD,
          keyword,
          NULL,
          TKUI_CODE_SYNTAX_IGNORE_CASE,
          0 },
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_TYPE, "when", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_TYPE, "Число", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_REGION,
          TKUI_CODE_TOKEN_COMMENT,
          open,
          close,
          TKUI_CODE_SYNTAX_MULTILINE | TKUI_CODE_SYNTAX_NESTED,
          0 },
        { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_STRING, "\"", "\"", 0, '\\' },
        { TKUI_CODE_SYNTAX_LINE, TKUI_CODE_TOKEN_COMMENT, "--", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_SYMBOL, TKUI_CODE_TOKEN_OPERATOR, "=>", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_SYMBOL, TKUI_CODE_TOKEN_OPERATOR, "→", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_REGION,
          TKUI_CODE_TOKEN_PLAIN,
          "[[",
          "]]",
          TKUI_CODE_SYNTAX_MULTILINE,
          0 },
        { TKUI_CODE_SYNTAX_NUMBER, TKUI_CODE_TOKEN_NUMBER, NULL, NULL, 0, 0 }
    };
    static const char text[] = "WHEN when whenever end_when when2 xwhen Число число x→when => "
                               "12.5e-2 0xff 0b101 .25 1..2 [[when 99]] "
                               "\"when \\\"Число\" -- when\r\n/* when\r\n/* nested */ tail */ when";

    static const struct
    {
        const char *literal;
        tkui_code_token_kind kind;
    } expected[] = { { "WHEN", TKUI_CODE_TOKEN_KEYWORD },
                     { "when", TKUI_CODE_TOKEN_KEYWORD },
                     { "Число", TKUI_CODE_TOKEN_TYPE },
                     { "=>", TKUI_CODE_TOKEN_OPERATOR },
                     { "→", TKUI_CODE_TOKEN_OPERATOR },
                     { "12.5e-2", TKUI_CODE_TOKEN_NUMBER },
                     { "0xff", TKUI_CODE_TOKEN_NUMBER },
                     { "0b101", TKUI_CODE_TOKEN_NUMBER },
                     { ".25", TKUI_CODE_TOKEN_NUMBER },
                     { "1", TKUI_CODE_TOKEN_NUMBER },
                     { ".2", TKUI_CODE_TOKEN_NUMBER },
                     { "\"when \\\"Число\"", TKUI_CODE_TOKEN_STRING },
                     { "-- when", TKUI_CODE_TOKEN_COMMENT },
                     { "/* when\r\n/* nested */ tail */", TKUI_CODE_TOKEN_COMMENT } };

    tkui_code_syntax *syntax = NULL;
    tkui_code_document *d = NULL;
    const tkui_code_span *spans = NULL;
    size_t count = 0, i;
    const char *comment = strstr(text, "/* when");
    const char *end = strstr(text, "tail */") + 5;
    int ok = tkui_code_syntax_create_rules(rules, sizeof(rules) / sizeof(rules[0]), &syntax) ==
                 TKUI_OK &&
             tkui_code_document_create(text, &d) == TKUI_OK;
    /* The stream should not read the modified array and delimiters of the caller code. */
    keyword[0] = 'X';
    open[0] = 'X';
    close[0] = 'X';
    memset(rules, 0, sizeof(rules));
    ok = ok && tkui_code_syntax_submit(syntax, d) && wait_result(syntax, d, &spans, &count) == 1 &&
         count == 16 &&
         has_span(spans,
                  count,
                  TKUI_CODE_TOKEN_KEYWORD,
                  (size_t)(strstr(text, "→when") - text) + strlen("→"),
                  (size_t)(strstr(text, "→when") - text) + strlen("→when"));
    for (i = 0; ok && i < sizeof(expected) / sizeof(expected[0]); ++i)
    {
        size_t start = (size_t)(strstr(text, expected[i].literal) - text);
        /* Single 1 is checked in the range expression, not within the first number. */
        if (strcmp(expected[i].literal, "1") == 0)
        {
            start = (size_t)(strstr(text, "1..2") - text);
        }
        else if (strcmp(expected[i].literal, ".2") == 0)
        {
            start = (size_t)(strstr(text, "1..2") - text) + 2;
        }
        ok = has_span(spans, count, expected[i].kind, start, start + strlen(expected[i].literal));
    }
    if (ok)
    {
        size_t last = strlen(text) - 4;
        ok = has_span(spans, count, TKUI_CODE_TOKEN_KEYWORD, last, last + 4) &&
             tkui_code_document_replace(d, (size_t)(end - text), (size_t)(end - text) + 2, "") ==
                 TKUI_OK &&
             tkui_code_syntax_submit(syntax, d) && wait_result(syntax, d, &spans, &count) == 1 &&
             has_span(
                 spans, count, TKUI_CODE_TOKEN_COMMENT, (size_t)(comment - text), strlen(text) - 2);
    }
    tkui_code_syntax_destroy(syntax);
    tkui_code_document_destroy(d);
    return ok;
}

/**
 * @brief Checks for invalid rules and empty schema failure.
 * @return 1 if contracts are met, otherwise 0.
 */
static int custom_rules_validation(void)
{
    static const tkui_code_syntax_rule invalid[] = {
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_KEYWORD, "", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_KEYWORD, "bad word", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_KEYWORD, "2word", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_KEYWORD, "\xc0\xaf", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_COMMENT, "/*", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_COMMENT, "/*", "\x80", 0, 0 },
        { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_KEYWORD, "if", "end", 0, 0 },
        { TKUI_CODE_SYNTAX_LINE, TKUI_CODE_TOKEN_COMMENT, "//", NULL, TKUI_CODE_SYNTAX_NESTED, 0 },
        { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_STRING, "\"", "\"", 0, '\n' },
        { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_STRING, "\"", "\"", TKUI_CODE_SYNTAX_NESTED, 0 },
        { TKUI_CODE_SYNTAX_NUMBER, TKUI_CODE_TOKEN_NUMBER, "0", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_SYMBOL, TKUI_CODE_TOKEN_COUNT, ":", NULL, 0, 0 },
        { (tkui_code_syntax_match)99, TKUI_CODE_TOKEN_STRING, "!", NULL, 0, 0 },
        { TKUI_CODE_SYNTAX_SYMBOL, TKUI_CODE_TOKEN_OPERATOR, "!", NULL, 128, 0 }
    };
    tkui_code_syntax *syntax = NULL;
    tkui_code_document *d = NULL;
    const tkui_code_span *spans = NULL;
    size_t count = 0, i;
    int ok;
    for (i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
    {
        if (tkui_code_syntax_create_rules(&invalid[i], 1, &syntax) != TKUI_ERROR_ARGUMENT || syntax)
        {
            tkui_code_syntax_destroy(syntax);
            return 0;
        }
    }
    if (tkui_code_syntax_create_rules(NULL, 1, &syntax) != TKUI_ERROR_ARGUMENT ||
        tkui_code_syntax_create_rules(invalid, SIZE_MAX, &syntax) != TKUI_ERROR_ARGUMENT ||
        tkui_code_syntax_create_rules(NULL, 0, NULL) != TKUI_ERROR_ARGUMENT)
    {
        return 0;
    }
    ok = tkui_code_syntax_create_rules(NULL, 0, &syntax) == TKUI_OK &&
         tkui_code_document_create("if 12 \"text\" // comment", &d) == TKUI_OK &&
         tkui_code_syntax_submit(syntax, d) && wait_result(syntax, d, &spans, &count) == 1 &&
         count == 0;
    tkui_code_syntax_destroy(syntax);
    tkui_code_document_destroy(d);
    return ok;
}

/**
 * @brief Checks for incomplete strings, Unicode screening, and case separation.
 * @return 1 for exact ranges on the borders of lines and the image, otherwise 0.
 */
static int custom_rule_regions(void)
{
    static const struct
    {
        const char *text;
        const char *start;
        const char *end;
        unsigned flags;
        char escape;
        size_t token_end;
    } cases[] = { { "\"а\\я\"", "\"", "\"", 0, '\\', sizeof("\"а\\я\"") - 1 },
                  { "\"a\\\r\nnext", "\"", "\"", 0, '\\', 3 },
                  { "\"a\r\nnext", "\"", "\"", TKUI_CODE_SYNTAX_MULTILINE, 0, 8 },
                  { "BEGIN text end!", "begin", "END", TKUI_CODE_SYNTAX_IGNORE_CASE, 0, 14 },
                  { "«текст»!", "«", "»", 0, 0, sizeof("«текст»") - 1 },
                  { "\"trailing\\", "\"", "\"", 0, '\\', 10 } };

    size_t i;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        tkui_code_syntax_rule rule = { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_STRING,
                                       cases[i].start,          cases[i].end,
                                       cases[i].flags,          cases[i].escape };
        tkui_code_syntax *syntax = NULL;
        tkui_code_document *d = NULL;
        const tkui_code_span *spans = NULL;
        size_t count = 0;
        int ok = tkui_code_syntax_create_rules(&rule, 1, &syntax) == TKUI_OK &&
                 tkui_code_document_create(cases[i].text, &d) == TKUI_OK &&
                 tkui_code_syntax_submit(syntax, d) &&
                 wait_result(syntax, d, &spans, &count) == 1 && count == 1 &&
                 has_span(spans, count, TKUI_CODE_TOKEN_STRING, 0, cases[i].token_end);
        tkui_code_syntax_destroy(syntax);
        tkui_code_document_destroy(d);
        if (!ok)
        {
            fprintf(stderr, "custom region %zu\n", i);
            return 0;
        }
    }
    return 1;
}

/** @brief The adapter state belongs to the background flow between submit and poll readiness. */
typedef struct parse_check
{
    SDL_ThreadID ui;
    int full, incremental, reject;
    tkui_code_parse_edit edit;
} parse_check;

/**
 * @brief Tests the serialization of calls and the range for the external parse tree.
 * @param user Borrowed state of verification.
 * @param text An unchangeable UTF-8 snapshot with zero.
 * @param length Number of bytes of snapshot.
 * @param edit Bypass revisions, NULL for full initialization.
 * @param emit Receiver of the backlight range.
 * @param sink The valid until returned emit context.
 * @return 1 for output, 0 for the modeled adapter error.
 */
static int custom_parser(void *user,
                         const char *text,
                         size_t length,
                         const tkui_code_parse_edit *edit,
                         tkui_code_emit_fn emit,
                         void *sink)
{
    parse_check *check = (parse_check *)user;
    tkui_code_span span = { 0, length, TKUI_CODE_TOKEN_STRING };
    if (strlen(text) != length || check->ui == SDL_GetCurrentThreadID())
    {
        return 0;
    }
    if (edit)
    {
        check->edit = *edit;
        ++check->incremental;
    }
    else
    {
        ++check->full;
    }
    return !check->reject && emit(sink, span);
}

/**
 * @brief Checks UTF-8 coordinates, plugin failure, and resubmission of the same version.
 * @return 1 on success, otherwise 0.
 */
static int external_syntax(void)
{
    tkui_code_document *d = NULL;
    parse_check check = { 0 };
    tkui_code_syntax *worker = tkui_code_syntax_create(custom_parser, &check);
    const tkui_code_span *spans;
    size_t count;
    int ok;
    check.ui = SDL_GetCurrentThreadID();
    ok = worker && tkui_code_document_create("к\r\ncat", &d) == TKUI_OK &&
         tkui_code_syntax_submit(worker, d) && wait_result(worker, d, &spans, &count) == 1 &&
         check.full == 1 && count == 1 && tkui_code_document_replace(d, 5, 7, "од\nz") == TKUI_OK &&
         tkui_code_syntax_submit(worker, d) && wait_result(worker, d, &spans, &count) == 1 &&
         check.incremental == 1 && check.edit.start == 5 && check.edit.old_end == 7 &&
         check.edit.new_end == 11 && check.edit.start_point.row == 1 &&
         check.edit.start_point.column == 1 && check.edit.old_end_point.column == 3 &&
         check.edit.new_end_point.row == 2 && check.edit.new_end_point.column == 1;
    if (ok)
    {
        check.reject = 1;
        ok = tkui_code_document_replace(d, 0, 2, "я") == TKUI_OK &&
             tkui_code_syntax_submit(worker, d) && wait_result(worker, d, &spans, &count) == -1;
        check.reject = 0;
        ok = ok && tkui_code_syntax_submit(worker, d) &&
             wait_result(worker, d, &spans, &count) == 1 && check.full == 2;
    }
    tkui_code_syntax_destroy(worker);
    tkui_code_document_destroy(d);
    return ok;
}

/**
 * @brief Compares a small document with the expected content.
 * @param d Readable document, not NULL.
 * @param expected UTF-8 sample, no more than 127 bytes without zero.
 * @return 1 for an exact byte match.
 */
static int equals(tkui_code_document *d, const char *expected)
{
    char bytes[128];
    size_t size = strlen(expected);
    return size <= sizeof(bytes) && tkui_code_document_length(d) == size &&
           tkui_code_document_read(d, 0, bytes, size) == size && memcmp(bytes, expected, size) == 0;
}

/**
 * @brief Checks Unicode RegEx, null matches, transaction undo, and error patterns.
 * @return 1 if all scenarios are successful, otherwise 0.
 */
static int search_editor(void)
{
    const char text[] = "Кот 12\r\nкот 123\nE\xcc\x81";
    tkui_code_document *d = NULL;
    size_t start, end, count = 99;
    unsigned regex = TKUI_CODE_SEARCH_REGEX;
    int ok =
        tkui_code_document_create(text, &d) == TKUI_OK &&
        tkui_code_search(
            d, "^к(от|ит)\\s[0-9]+$", regex | TKUI_CODE_SEARCH_IGNORE_CASE, 0, &start, &end) == 1 &&
        start == 0 && end == 9 && tkui_code_search(d, "12|123", regex, 11, &start, &end) == 1 &&
        end - start == 3 && tkui_code_search(d, ".", regex, 1, &start, &end) == -1 &&
        tkui_code_search(d, "[z-a]", regex, 0, &start, &end) == -1 &&
        tkui_code_search(d, "abc", regex, 0, &start, &end) == 0 &&
        tkui_code_replace_all(d, "\\d+", "[$&]$$", regex, &count) && count == 2 &&
        equals(d, "Кот [12]$\r\nкот [123]$\nE\xcc\x81") &&
        tkui_code_document_command(d, TKUI_CODE_UNDO, 0) == TKUI_OK && equals(d, text) &&
        tkui_code_replace_all(d, "^", "!", regex, &count) && count == 3 &&
        equals(d, "!Кот 12\r\n!кот 123\n!E\xcc\x81") &&
        tkui_code_replace_all(d, "E", "a", 0, &count) && count == 1 &&
        equals(d, "!Кот 12\r\n!кот 123\n!a\xcc\x81");
    tkui_code_document_destroy(d);
    return ok;
}

/**
 * @brief Checks for common replacement patterns, looping, and saving the original selection in undo.
 * @return 1 if all scenarios are successful, otherwise 0.
 */
static int replace_next_match(void)
{
    const char original[] = "9 12 34 8";
    const char replacement[] = "<$0>\\n\\t\\\\$$\\q";
    const tkui_code_selection range = { 2, 7 };
    const tkui_code_selection selection = { 7, 5 };
    const unsigned regex = TKUI_CODE_SEARCH_REGEX;
    tkui_code_document *document = NULL;
    size_t count = 99;
    int ok =
        tkui_code_document_create(original, &document) == TKUI_OK &&
        tkui_code_document_set_selections(document, &selection, 1) == TKUI_OK &&
        tkui_code_replace_next_in_range(document, "\\d+", replacement, regex, &range, &count) &&
        count == 1 && equals(document, "9 <12>\n\t\\$\\q 34 8") &&
        tkui_code_document_command(document, TKUI_CODE_UNDO, 0) == TKUI_OK &&
        equals(document, original) &&
        tkui_code_document_selection(document, 0).anchor == selection.anchor &&
        tkui_code_document_selection(document, 0).caret == selection.caret &&
        tkui_code_replace_next_in_range(
            document, "\\d+", "<$0>", regex | TKUI_CODE_SEARCH_REPLACE_CURRENT, &range, &count) &&
        count == 1 && equals(document, "9 12 <34> 8") &&
        tkui_code_document_command(document, TKUI_CODE_UNDO, 0) == TKUI_OK &&
        tkui_code_replace_next_in_range(document, "8", "x", 0, &range, &count) && count == 0 &&
        !tkui_code_replace_next_in_range(document, "[", "x", regex, &range, &count) && count == 0 &&
        equals(document, original) &&
        tkui_code_replace_all_in_range(document, "\\d+", replacement, regex, &range, &count) &&
        count == 2 && equals(document, "9 <12>\n\t\\$\\q <34>\n\t\\$\\q 8") &&
        tkui_code_document_set_text(document, "E\xcc\x81") == TKUI_OK &&
        tkui_code_replace_next_in_range(document, "E", "$0\\n", 0, NULL, &count) && count == 1 &&
        equals(document, "$0\\n\xcc\x81");
    tkui_code_document_destroy(document);
    return ok;
}

/**
 * @brief Checks whole words in search, count, and undo substitution.
 * @return 1 if all scenarios are successful, otherwise 0.
 */
static int search_whole_words(void)
{
    const char text[] = "котёнок кот_1 КОТ\r\nкот. E\xcc\x81";
    tkui_code_document *document = NULL;
    size_t start, end, count;
    const unsigned whole = TKUI_CODE_SEARCH_WHOLE_WORD;
    const unsigned regex = TKUI_CODE_SEARCH_REGEX | whole;
    int ok =
        tkui_code_document_create(text, &document) == TKUI_OK &&
        tkui_code_search(document, "кот", whole, 0, &start, &end) == 1 &&
        end - start == strlen("кот") && strcmp(text + start, "кот. E\xcc\x81") == 0 &&
        tkui_code_count_matches(document, "кот", whole | TKUI_CODE_SEARCH_IGNORE_CASE, &count) &&
        count == 2 && tkui_code_search(document, "E", whole, 0, &start, &end) == 0 &&
        tkui_code_search(document, "^", regex, 0, &start, &end) == 0 &&
        tkui_code_search(document, "кот|кот\\. E", regex, 0, &start, &end) == 1 &&
        end - start == strlen("кот") && strcmp(text + start, "кот. E\xcc\x81") == 0 &&
        tkui_code_replace_all(document, "кот", "пёс", whole, &count) && count == 1 &&
        equals(document, "котёнок кот_1 КОТ\r\nпёс. E\xcc\x81") &&
        tkui_code_document_command(document, TKUI_CODE_UNDO, 0) == TKUI_OK &&
        equals(document, text);
    tkui_code_document_destroy(document);
    return ok;
}

/**
 * @brief Checks for reverse selection, search bounds, and combination with whole words.
 * @return 1 if all scenarios are successful, otherwise 0.
 */
static int search_previous_match(void)
{
    const char text[] = "abc abc\r\nабв абв_1";
    tkui_code_document *document = NULL;
    size_t start, end;
    const unsigned regex = TKUI_CODE_SEARCH_REGEX;
    const unsigned whole = TKUI_CODE_SEARCH_WHOLE_WORD;
    int ok = tkui_code_document_create(text, &document) == TKUI_OK &&
             tkui_code_search_previous(document, "bc|abc", regex, 8, &start, &end) == 1 &&
             start == 4 && end == 7 &&
             tkui_code_search_previous(document, "bc|abc", regex, 6, &start, &end) == 1 &&
             start == 0 && end == 3 &&
             tkui_code_search_previous(document, "abc$", regex, 3, &start, &end) == 0 &&
             tkui_code_search_previous(document, "$", regex, 8, &start, &end) == 1 && start == 7 &&
             end == 7 &&
             tkui_code_search_previous(document, "абв", whole, strlen(text), &start, &end) == 1 &&
             start == 9 && end == 15 &&
             tkui_code_search_previous(document, ".", regex, 10, &start, &end) == -1;
    tkui_code_document_destroy(document);
    return ok;
}

/**
 * @brief Checks multi-selection by pattern and atomic editing of selected matches.
 * @return 1 if all scenarios are successful, otherwise 0.
 */
static int select_search_matches(void)
{
    const char text[] = "E\xcc\x81 E e";
    tkui_code_document *document = NULL;
    const unsigned flags = TKUI_CODE_SEARCH_REGEX | TKUI_CODE_SEARCH_IGNORE_CASE;
    size_t count = 0;
    int ok = tkui_code_document_create(text, &document) == TKUI_OK &&
             tkui_code_select_matches(document, "[E]", flags, &count) == TKUI_OK && count == 2 &&
             tkui_code_document_selection(document, 0).anchor == 4 &&
             tkui_code_document_selection(document, 1).caret == 7 &&
             tkui_code_select_matches(document, "^", flags, &count) == TKUI_OK && count == 0 &&
             tkui_code_select_matches(document, "[", flags, &count) == TKUI_ERROR_ARGUMENT &&
             count == 0 && tkui_code_document_selection_count(document) == 2 &&
             tkui_code_document_insert(document, "x", 0) == TKUI_OK &&
             equals(document, "E\xcc\x81 x x") &&
             tkui_code_document_command(document, TKUI_CODE_UNDO, 0) == TKUI_OK &&
             equals(document, text);
    tkui_code_document_destroy(document);
    return ok;
}

/**
 * @brief Tests search and replace in the field while preserving the document context.
 * @return 1 if the search, selection, and unreplace boundaries are correct, otherwise 0.
 */
static int search_in_range(void)
{
    const char text[] = "cat xcat cat\r\ncat cat";
    const tkui_code_selection range = { 5, 17 };
    const tkui_code_selection line_tail = { 9, 12 };
    const tkui_code_selection invalid = { 5, 13 };
    const unsigned regex = TKUI_CODE_SEARCH_REGEX;
    const unsigned whole = TKUI_CODE_SEARCH_WHOLE_WORD;
    tkui_code_document *document = NULL;
    size_t start = 0, end = 0, count = 0;
    int ok = tkui_code_document_create(text, &document) == TKUI_OK &&
             tkui_code_search_in_range(document, "cat", whole, &range, 5, 0, &start, &end) == 1 &&
             start == 9 && end == 12 &&
             tkui_code_search_in_range(document, "cat", whole, &range, 17, 1, &start, &end) == 1 &&
             start == 14 && end == 17 &&
             tkui_code_search_in_range(document, "^cat", regex, &range, 5, 0, &start, &end) == 1 &&
             start == 14 &&
             tkui_code_search_in_range(document, "cat$", regex, &range, 14, 0, &start, &end) == 0 &&
             tkui_code_search_in_range(document, "cat ", 0, &range, 14, 0, &start, &end) == 0 &&
             tkui_code_search_in_range(document, "cat", 0, &invalid, 5, 0, &start, &end) == -1 &&
             tkui_code_select_matches_in_range(document, "cat", whole, &range, &count) == TKUI_OK &&
             count == 2 && tkui_code_document_selection(document, 0).anchor == 9 &&
             tkui_code_document_selection(document, 1).caret == 17 &&
             tkui_code_replace_all_in_range(document, "cat", "doggy", whole, &range, &count) &&
             count == 2 && equals(document, "cat xcat doggy\r\ndoggy cat") &&
             tkui_code_document_command(document, TKUI_CODE_UNDO, 0) == TKUI_OK &&
             equals(document, text) &&
             tkui_code_replace_all_in_range(document, "$", "!", regex, &line_tail, &count) &&
             count == 1 && equals(document, "cat xcat cat!\r\ncat cat") &&
             tkui_code_document_command(document, TKUI_CODE_UNDO, 0) == TKUI_OK &&
             tkui_code_replace_all_in_range(document, "cat*", "X", regex, &range, &count) &&
             count == 3 && equals(document, "cat xX X\r\nX cat");
    tkui_code_document_destroy(document);
    return ok;
}

/**
 * @brief Passes the category from the context to the external parser's regular contract.
 * @param user Borrowed tkui_code_token_kind before worker completion, not NULL.
 * @param text Borrowing UTF-8 snapshot before return; not read here.
 * @param length Size of the image in bytes without zero.
 * @param edit Edit or NULL; not used here.
 * @param emit Required token receiver.
 * @param sink Borrowing context of the receiver before return.
 * @return 1 for an empty document or the result of adding one token.
 */
static int category_parser(void *user,
                           const char *text,
                           size_t length,
                           const tkui_code_parse_edit *edit,
                           tkui_code_emit_fn emit,
                           void *sink)
{
    tkui_code_span span = { 0, length, *(const tkui_code_token_kind *)user };
    (void)text;
    (void)edit;
    return !length || emit(sink, span);
}

/**
 * @brief Checks the same range of user categories in rules and callbacks.
 * @return 1 when accepting range edges and rejecting reserved identifiers.
 */
static int custom_categories(void)
{
    static const tkui_code_token_kind kinds[] = {
        TKUI_CODE_TOKEN_CUSTOM_FIRST,
        TKUI_CODE_TOKEN_CUSTOM_LAST,
        TKUI_CODE_TOKEN_COUNT,
        (tkui_code_token_kind)(TKUI_CODE_TOKEN_CUSTOM_FIRST - 1),
        (tkui_code_token_kind)(TKUI_CODE_TOKEN_CUSTOM_LAST + 1),
        (tkui_code_token_kind)-1
    };
    tkui_code_document *document = NULL;
    size_t i;
    int ok = tkui_code_document_create("heading", &document) == TKUI_OK;
    for (i = 0; ok && i < sizeof(kinds) / sizeof(kinds[0]); ++i)
    {
        tkui_code_token_kind kind = kinds[i];
        tkui_code_syntax *worker = NULL;
        const tkui_code_span *spans = NULL;
        size_t count = 0;
        int valid = i < 2;
        tkui_code_syntax_rule rule = { TKUI_CODE_SYNTAX_WORD, kind, "heading", NULL, 0, 0 };
        tkui_status status = tkui_code_syntax_create_rules(&rule, 1, &worker);
        if (valid)
        {
            ok = status == TKUI_OK && tkui_code_syntax_submit(worker, document) &&
                 wait_result(worker, document, &spans, &count) == 1 && count == 1 &&
                 spans[0].kind == kind;
        }
        else
        {
            ok = status == TKUI_ERROR_ARGUMENT && !worker;
        }
        tkui_code_syntax_destroy(worker);
        worker = NULL;
        worker = tkui_code_syntax_create(category_parser, &kind);
        ok = ok && worker && tkui_code_syntax_submit(worker, document);
        if (ok)
        {
            int result = wait_result(worker, document, &spans, &count);
            ok = valid ? result == 1 && count == 1 && spans[0].kind == kind : result == -1;
        }
        tkui_code_syntax_destroy(worker);
    }
    tkui_code_document_destroy(document);
    return ok;
}

/**
 * @brief Checks the input rules of each built-in language independently of the UI.
 * @return 1 when prefixes, block comments and autopair sets are consistent.
 */
static int editing_presets(void)
{
    static const char *const prefixes[TKUI_CODE_LANGUAGE_COUNT] = { "//", "//", "#",  "//", "//",
                                                                    "//", "//", "//", "//", "//",
                                                                    "//", "//", "#",  "--", "#" };
    tkui_code_editing_rules rules;
    int language, ok = 1;
    tkui_code_editing_rules_init(&rules);
    const char *saved = rules.line_comment;
    if (tkui_code_editing_rules_preset(TKUI_CODE_LANGUAGE_COUNT, &rules) != TKUI_ERROR_ARGUMENT ||
        rules.line_comment != saved ||
        tkui_code_editing_rules_preset((tkui_code_language)-1, &rules) != TKUI_ERROR_ARGUMENT ||
        tkui_code_editing_rules_preset(TKUI_CODE_LANGUAGE_C, NULL) != TKUI_ERROR_ARGUMENT)
    {
        return 0;
    }
    for (language = 0; ok && language < TKUI_CODE_LANGUAGE_COUNT; ++language)
    {
        tkui_code_document *document = NULL;
        char actual[32] = { 0 }, expected[32];
        int no_block = language == TKUI_CODE_LANGUAGE_PYTHON ||
                       language == TKUI_CODE_LANGUAGE_RUBY || language == TKUI_CODE_LANGUAGE_BASH;
        ok = tkui_code_editing_rules_preset((tkui_code_language)language, &rules) == TKUI_OK &&
             strcmp(rules.line_comment, prefixes[language]) == 0 &&
             (rules.block_comment_start == NULL) == no_block &&
             tkui_code_document_create("word", &document) == TKUI_OK &&
             tkui_code_document_set_editing_rules(document, &rules) == TKUI_OK &&
             tkui_code_document_command(document, TKUI_CODE_COMMENT, 0) == TKUI_OK;
        if (ok)
        {
            snprintf(expected, sizeof(expected), "%s word", prefixes[language]);
            size_t length = tkui_code_document_read(document, 0, actual, sizeof(actual) - 1);
            ok = length == strlen(expected) && strcmp(actual, expected) == 0;
        }
        if (ok && no_block)
        {
            ok = tkui_code_document_command(document, TKUI_CODE_BLOCK_COMMENT, 0) ==
                 TKUI_ERROR_UNSUPPORTED;
        }
        if (ok && (language == TKUI_CODE_LANGUAGE_RUST || language == TKUI_CODE_LANGUAGE_SWIFT))
        {
            size_t i;
            for (i = 0; i < rules.auto_pair_count; ++i)
            {
                ok = ok && rules.auto_pairs[i].open != '\'';
            }
        }
        tkui_code_document_destroy(document);
    }
    return ok;
}

/**
 * @brief Runs highlight and search service checks without opening a window.
 * @return 0 on success, 1 with the failed group name in stderr.
 */
int main(void)
{
    if (!editing_presets())
    {
        fputs("editing_presets\n", stderr);
        return 1;
    }
    if (!custom_categories())
    {
        fputs("custom_categories\n", stderr);
        return 1;
    }
    if (!builtin_syntax())
    {
        fputs("builtin_syntax\n", stderr);
        return 1;
    }
    if (!external_syntax())
    {
        fputs("external_syntax\n", stderr);
        return 1;
    }
    if (!cpp_tokens())
    {
        fputs("cpp_tokens\n", stderr);
        return 1;
    }
    if (!language_schemes())
    {
        fputs("language_schemes\n", stderr);
        return 1;
    }
    if (!preset_boundaries())
    {
        fputs("preset_boundaries\n", stderr);
        return 1;
    }
    if (!custom_rules() || !custom_rules_validation() || !custom_rule_regions())
    {
        fputs("custom_rules\n", stderr);
        return 1;
    }
    if (!search_editor() || !replace_next_match() || !search_whole_words() ||
        !search_previous_match() || !select_search_matches() || !search_in_range())
    {
        fputs("search_editor\n", stderr);
        return 1;
    }
    return 0;
}
