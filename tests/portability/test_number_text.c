/** @file test_number_text.c @brief Common syntax checks and NumberBox entries. */
#include <tactik/core/tkui_number_text.h>
#include <tactik/core/tkui_number_model.h>
#include <float.h>
#include <stdio.h>
#include <string.h>

static int failures;

/**
 * @brief Considers contract breach independent of NDEBUG.
 * @param condition Nonzero on success.
 * @param line Source line number of the check.
 * @return Returns nothing; increases the counter on error.
 */
static void check(int condition, int line)
{
    if (!condition)
    {
        fprintf(stderr, "number text: %d\n", line);
        ++failures;
    }
}

#define CHECK(value) check((value) != 0, __LINE__)

/**
 * @brief Checks priorities, full parsing, limits, and atomicity of errors.
 * @return Does not return anything; diagnoses violations via CHECK.
 */
static void parsing(void)
{
    const char *invalid[] = { "1x",  "1/0", "1e",  "1e400",    "(1+2",    "2^^3",
                              "nan", "inf", "1,5", "\xc0\xaf", "(-2)^0.5" };
    char long_text[TKUI_NUMBER_TEXT_LIMIT + 2];
    double value = 42.0;
    size_t index;
    CHECK(tkui_core_number_parse("  \t\r\n", 0, &value));
    CHECK(tkui_core_number_is_empty(value));
    CHECK(tkui_core_number_parse("-1.25e+2", 0, &value) && value == -125.0);
    CHECK(tkui_core_number_parse("2+3*4", 1, &value) && value == 14.0);
    CHECK(tkui_core_number_parse("(2+3)*4", 1, &value) && value == 20.0);
    CHECK(tkui_core_number_parse("2^3^2", 1, &value) && value == 512.0);
    CHECK(tkui_core_number_parse("-2^2", 1, &value) && value == -4.0);
    CHECK(tkui_core_number_parse("2^-2", 1, &value) && value == 0.25);
    CHECK(tkui_core_number_parse("9^0.5", 1, &value) && value > 2.999999 && value < 3.000001);
    value = 42.0;
    CHECK(!tkui_core_number_parse(NULL, 1, &value) && value == 42.0);
    CHECK(!tkui_core_number_parse("1", 1, NULL));
    CHECK(!tkui_core_number_parse("1+2", 0, &value) && value == 42.0);
    for (index = 0; index < sizeof(invalid) / sizeof(invalid[0]); ++index)
    {
        CHECK(!tkui_core_number_parse(invalid[index], 1, &value) && value == 42.0);
    }
    memset(long_text, ' ', sizeof(long_text));
    long_text[TKUI_NUMBER_TEXT_LIMIT] = 0;
    CHECK(tkui_core_number_parse(long_text, 1, &value) && tkui_core_number_is_empty(value));
    long_text[TKUI_NUMBER_TEXT_LIMIT] = ' ';
    long_text[TKUI_NUMBER_TEXT_LIMIT + 1] = 0;
    value = 42.0;
    CHECK(!tkui_core_number_parse(long_text, 1, &value) && value == 42.0);
    memset(long_text, '-', 100);
    long_text[100] = '1';
    long_text[101] = 0;
    CHECK(!tkui_core_number_parse(long_text, 1, &value) && value == 42.0);
}

/**
 * @brief Checks for writing extreme doubles, requesting size and saving small buffer.
 * @return Returns nothing; NaN and Infinity are created without arithmetic exceptions.
 */
static void formatting(void)
{
    const double values[] = { 0.0, -0.0, 0.1, -1.25, 1e-6, 1e-7, 1e17, DBL_MIN, DBL_MAX };
    char text[40];
    double parsed, special;
    uint64_t bits = UINT64_C(0x7ff0000000000000);
    size_t index, required;
    for (index = 0; index < sizeof(values) / sizeof(values[0]); ++index)
    {
        required = tkui_core_number_format(values[index], NULL, 0);
        CHECK(required > 1 && required <= sizeof(text));
        memset(text, '#', sizeof(text));
        CHECK(tkui_core_number_format(values[index], text, required - 1) == required);
        CHECK(text[0] == '#' && text[sizeof(text) - 1] == '#');
        CHECK(tkui_core_number_format(values[index], text, sizeof(text)) == required);
        CHECK(strlen(text) + 1 == required);
        CHECK(tkui_core_number_parse(text, 0, &parsed));
        /* Keep the accuracy of the previous decimal scaling, including extreme numbers. */
        if (values[index] == 0.0)
        {
            CHECK(parsed == 0.0);
        }
        else
        {
            double relative = parsed / values[index] - 1.0;
            CHECK(relative >= -8 * DBL_EPSILON && relative <= 8 * DBL_EPSILON);
        }
    }
    CHECK(tkui_core_number_format(tkui_core_number_empty(), text, sizeof(text)) == 1 && !text[0]);
    memcpy(&special, &bits, sizeof(special));
    memcpy(text, "unchanged", sizeof("unchanged"));
    CHECK(!tkui_core_number_format(special, text, sizeof(text)) && !strcmp(text, "unchanged"));
    bits = 1;
    memcpy(&special, &bits, sizeof(special));
    CHECK(tkui_core_number_format(special, text, sizeof(text)) > 1);
    CHECK(tkui_core_number_parse(text, 0, &parsed) && parsed == special);
}

/**
 * @brief Runs headless numeric text validation without SDK and resources.
 * @return 0 on success, otherwise 1.
 */
int main(void)
{
    parsing();
    formatting();
    return failures ? 1 : 0;
}
