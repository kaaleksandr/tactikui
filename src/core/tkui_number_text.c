/** @file tkui_number_text.c @brief Independent expression parsing and ASCII-notation NumberBox. */
#include "tkui_number_text.h"
#include "tkui_number_model.h"
#include <stdio.h>
#include <string.h>

/** @brief The recursion limit limits the stack on untrusted input. */
enum
{
    NUMBER_PARSE_DEPTH = 48
};

/** @brief Borrowing ASCII input and limited context of recursive analysis. */
typedef struct number_parser
{
    const char *cursor;
    char decimal_separator;
    int allow_expressions;
    int has_error;
    int recursion_depth;
} number_parser;

/**
 * @brief Moves the parse cursor through spaces, tabs, and line breaks.
 * @param parser The state that moves the cursor beyond the spaces.
 * @return No return value.
 */
static void number_skip_space(number_parser *parser)
{
    while (*parser->cursor == ' ' || *parser->cursor == '\t' || *parser->cursor == '\r' ||
           *parser->cursor == '\n')
    {
        ++parser->cursor;
    }
}

/**
 * @brief Decomposes addition and subtraction after higher priority operations.
 * @param parser A modifiable parse context with a cursor and an error sign; NULL is not allowed.
 * @return The numerical result of the parsed part; parser->has_error cannot be used.
 */
static double number_parse_sum(number_parser *parser);
/**
 * @brief Parses the unary sign with a depth limit of recursion.
 * @param parser A modifiable parse context with a cursor and an error sign; NULL is not allowed.
 * @return The numerical result of the parsed part; parser->has_error cannot be used.
 */
static double number_parse_unary(number_parser *parser);

/* Small steps preserve denormalized values without the intermediate 10^324. */
/**
 * @brief Scales a number by the power of ten, keeping small values.
 * @param value The initial numeric value.
 * @param exponent Decimal order of signs; result is value * 10^exponent.
 * @return The number value multiplied by 10 in the exponent; possible to reset small numbers.
 */
static double number_scale_decimal(double value, int exponent)
{
    while (exponent > 0 && tkui_core_number_finite(value))
    {
        if (exponent >= 16)
        {
            value *= 1.0e16;
            exponent -= 16;
        }
        else
        {
            value *= 10.0;
            --exponent;
        }
    }
    while (exponent < 0 && value != 0.0)
    {
        if (exponent <= -16)
        {
            value /= 1.0e16;
            exponent += 16;
        }
        else
        {
            value /= 10.0;
            ++exponent;
        }
    }
    return value;
}

/**
 * @brief Decomposes a decimal number with fraction and order.
 * @param parser Input status; the cursor and the parse error sign are updated.
 * @return The numerical result of the parsed part; parser->has_error cannot be used.
 */
static double number_parse_literal(number_parser *parser)
{
    double value = 0.0;
    int digits = 0, significant = 0, exponent = 0, fraction = 0;
    int exponent_value = 0, exponent_sign = 1, exponent_digits = 0;
    int significant_started = 0;
    while (1)
    {
        char character = *parser->cursor;
        if (character >= '0' && character <= '9')
        {
            int digit = character - '0';
            ++digits;
            if (fraction)
            {
                --exponent;
            }
            if (digit || significant_started)
            {
                significant_started = 1;
                if (significant < 17)
                {
                    value = value * 10.0 + digit;
                    ++significant;
                }
                else
                {
                    ++exponent;
                }
            }
            ++parser->cursor;
        }
        else if (!fraction && (character == '.' || character == parser->decimal_separator))
        {
            fraction = 1;
            ++parser->cursor;
        }
        else
        {
            break;
        }
    }
    if (!digits)
    {
        parser->has_error = 1;
        return 0.0;
    }
    if (*parser->cursor == 'e' || *parser->cursor == 'E')
    {
        ++parser->cursor;
        if (*parser->cursor == '+' || *parser->cursor == '-')
        {
            exponent_sign = *parser->cursor++ == '-' ? -1 : 1;
        }
        while (*parser->cursor >= '0' && *parser->cursor <= '9')
        {
            if (exponent_value < 10000)
            {
                exponent_value = exponent_value * 10 + (*parser->cursor - '0');
            }
            ++parser->cursor;
            ++exponent_digits;
        }
        if (!exponent_digits)
        {
            parser->has_error = 1;
        }
        exponent += exponent_sign * exponent_value;
    }
    if (value != 0.0 && exponent > 400)
    {
        parser->has_error = 1;
        return 0.0;
    }
    if (exponent < -400)
    {
        return 0.0;
    }
    value = number_scale_decimal(value, exponent);
    if (!tkui_core_number_finite(value))
    {
        parser->has_error = 1;
    }
    return value;
}

/**
 * @brief Parses the number or expression in parentheses with a nesting constraint.
 * @param parser Parse status; cursor, depth and error sign are updated on the spot.
 * @return The numerical result of the parsed part; parser->has_error cannot be used.
 */
static double number_parse_primary(number_parser *parser)
{
    double value;
    number_skip_space(parser);
    if (++parser->recursion_depth > NUMBER_PARSE_DEPTH)
    {
        parser->has_error = 1;
        --parser->recursion_depth;
        return 0.0;
    }
    if (parser->allow_expressions && *parser->cursor == '(')
    {
        ++parser->cursor;
        value = number_parse_sum(parser);
        number_skip_space(parser);
        if (*parser->cursor == ')')
        {
            ++parser->cursor;
        }
        else
        {
            parser->has_error = 1;
        }
    }
    else
    {
        value = number_parse_literal(parser);
    }
    --parser->recursion_depth;
    return value;
}

/* Binary normalization provides a quick convergence of the series atanh for the logarithm. */
/**
 * @brief Calculates the natural logarithm of a positive number without the standard library.
 * @param value A positive finite number.
 * @return Approximate natural logarithm of positive value.
 */
static double number_log(double value)
{
    double term, square, sum, ratio;
    int exponent = 0, divisor;
    while (value >= 2.0)
    {
        value *= 0.5;
        ++exponent;
    }
    while (value < 1.0)
    {
        value *= 2.0;
        --exponent;
    }
    ratio = (value - 1.0) / (value + 1.0);
    square = ratio * ratio;
    term = ratio;
    sum = term;
    for (divisor = 3; divisor <= 65; divisor += 2)
    {
        term *= square;
        sum += term / divisor;
    }
    return 2.0 * sum + exponent * 0.69314718055994530942;
}

/**
 * @brief Powers a number with a scope and overflow check.
 * @param parser The state in which has_error is set when the result is invalid.
 * @param base The basis of the degree.
 * @param exponent The ultimate value of the degree; an integer is required for a negative base.
 * @return Calculated degree; on error, parser->has_error is output and returns 0.
 */
static double number_power(number_parser *parser, double base, double exponent)
{
    double value = 1.0;
    int integer;
    if (exponent >= -2147483647.0 && exponent <= 2147483647.0)
    {
        integer = (int)exponent;
        if ((double)integer == exponent)
        {
            unsigned remaining = integer < 0 ? (unsigned)-integer : (unsigned)integer;
            if (integer < 0)
            {
                if (base == 0.0)
                {
                    parser->has_error = 1;
                    return 0.0;
                }
                base = 1.0 / base;
            }
            while (remaining && tkui_core_number_finite(value))
            {
                if (remaining & 1)
                {
                    value *= base;
                }
                remaining >>= 1;
                if (remaining)
                {
                    base *= base;
                }
            }
            if (!tkui_core_number_finite(value))
            {
                parser->has_error = 1;
            }
            return value;
        }
    }
    if (base == 0.0 && exponent > 0.0)
    {
        return 0.0;
    }
    if (base <= 0.0)
    {
        parser->has_error = 1;
        return 0.0;
    }
    {
        double argument = exponent * number_log(base);
        double remainder, term = 1.0;
        int binary_exponent, index;
        if (!tkui_core_number_finite(argument) || argument > 709.7827128933839731)
        {
            parser->has_error = 1;
            return 0.0;
        }
        if (argument < -745.1332191019411084)
        {
            return 0.0;
        }
        binary_exponent = (int)(argument / 0.69314718055994530942);
        remainder = argument - binary_exponent * 0.69314718055994530942;
        for (index = 1; index <= 24; ++index)
        {
            term *= remainder / index;
            value += term;
        }
        while (binary_exponent > 0)
        {
            value *= 2.0;
            --binary_exponent;
        }
        while (binary_exponent < 0)
        {
            value *= 0.5;
            ++binary_exponent;
        }
    }
    if (!tkui_core_number_finite(value))
    {
        parser->has_error = 1;
    }
    return value;
}

/**
 * @brief Decomposes the degreeing according to the priority of operations.
 * @param parser Parse status; cursor, depth and error sign are updated on the spot.
 * @return The numerical result of the parsed part; parser->has_error cannot be used.
 */
static double number_parse_power(number_parser *parser)
{
    double value = number_parse_primary(parser);
    number_skip_space(parser);
    if (parser->allow_expressions && !parser->has_error && *parser->cursor == '^')
    {
        double exponent;
        ++parser->cursor;
        /* The recursive index gives 2^3^2 = 2^(3^2) and allows negative powers. */
        exponent = number_parse_unary(parser);
        value = number_power(parser, value, exponent);
    }
    return value;
}

/**
 * @brief Parses the unary sign with a depth limit of recursion.
 * @param parser Parse status; cursor, depth and error sign are updated on the spot.
 * @return The numerical result of the parsed part; parser->has_error cannot be used.
 */
static double number_parse_unary(number_parser *parser)
{
    double value;
    number_skip_space(parser);
    if (++parser->recursion_depth > NUMBER_PARSE_DEPTH)
    {
        parser->has_error = 1;
        --parser->recursion_depth;
        return 0.0;
    }
    if (*parser->cursor == '+' || *parser->cursor == '-')
    {
        int negative = *parser->cursor++ == '-';
        value =
            parser->allow_expressions ? number_parse_unary(parser) : number_parse_literal(parser);
        if (negative)
        {
            value = -value;
        }
    }
    else
    {
        value = number_parse_power(parser);
    }
    --parser->recursion_depth;
    return value;
}

/**
 * @brief Decomposes multiplication and division, rejecting division by zero.
 * @param parser Parse status; cursor, depth and error sign are updated on the spot.
 * @return The numerical result of the parsed part; parser->has_error cannot be used.
 */
static double number_parse_product(number_parser *parser)
{
    double value = number_parse_unary(parser);
    number_skip_space(parser);
    while (parser->allow_expressions && !parser->has_error &&
           (*parser->cursor == '*' || *parser->cursor == '/'))
    {
        char operation = *parser->cursor++;
        double right = number_parse_unary(parser);
        if (operation == '/' && right == 0.0)
        {
            parser->has_error = 1;
        }
        else
        {
            value = operation == '*' ? value * right : value / right;
        }
        if (!tkui_core_number_finite(value))
        {
            parser->has_error = 1;
        }
        number_skip_space(parser);
    }
    return value;
}

/**
 * @brief Decomposes addition and subtraction after higher priority operations.
 * @param parser Parse status; cursor, depth and error sign are updated on the spot.
 * @return The numerical result of the parsed part; parser->has_error cannot be used.
 */
static double number_parse_sum(number_parser *parser)
{
    double value = number_parse_product(parser);
    number_skip_space(parser);
    while (parser->allow_expressions && !parser->has_error &&
           (*parser->cursor == '+' || *parser->cursor == '-'))
    {
        char operation = *parser->cursor++;
        double right = number_parse_product(parser);
        value = operation == '+' ? value + right : value - right;
        if (!tkui_core_number_finite(value))
        {
            parser->has_error = 1;
        }
        number_skip_space(parser);
    }
    return value;
}

/**
 * @brief Multiplies an array of decimal digits with a shift between the digits.
 * @param digits Decimal digits 0-9 from youngest to oldest; the array is updated on the spot.
 * @param count Address of the number of digits; updated when higher tiers are available.
 * @param factor The multiplier for the decimal array.
 * @param carry Initial carry-over from lower decimals.
 * @return No return value.
 */
static void number_decimal_multiply(unsigned char *digits, int *count, int factor, int carry)
{
    int index;
    for (index = 0; index < *count; ++index)
    {
        int value = digits[index] * factor + carry;
        digits[index] = (unsigned char)(value % 10);
        carry = value / 10;
    }
    while (carry)
    {
        digits[(*count)++] = (unsigned char)(carry % 10);
        carry /= 10;
    }
}

/**
 * @brief Rounds an exact decimal representation to the specified number of digits.
 * @param exact The exact decimal digits of the number from junior to senior.
 * @param exact_count The number of exact decimal digits in the source array.
 * @param precision Number of significant digits from 1 to 17.
 * @param digits Output ASCII digits from senior to junior without a terminating NUL.
 * @param exponent Decimal address; increases with moving rounding.
 * @return The number of significant digits recorded, no more than precision and exact_count.
 */
static int number_round_digits(
    const unsigned char *exact, int exact_count, int precision, char *digits, int *exponent)
{
    int count = (precision < exact_count ? precision : exact_count);
    int index;
    for (index = 0; index < count; ++index)
    {
        digits[index] = (char)('0' + exact[exact_count - index - 1]);
    }
    if (exact_count > count && exact[exact_count - count - 1] >= 5)
    {
        index = count - 1;
        while (index >= 0 && digits[index] == '9')
        {
            digits[index--] = '0';
        }
        if (index >= 0)
        {
            ++digits[index];
        }
        else
        {
            digits[0] = '1';
            ++*exponent;
        }
    }
    return count;
}

/* Precise integer arithmetic eliminates overflow for DBL_MAX and small numbers. */
/**
 * @brief Selects a short entry by the old NumberBox algorithm, maximum 17 significant digits.
 * @param value The finite number or NaN for which an empty string is formed.
 * @param text The ASCII output buffer is at least 40 elements, including the terminating NUL.
 * @return No return value.
 */
static void number_format_ascii(double value, char *text)
{
    unsigned char exact[800];
    char digits[17];
    char *output = text;
    uint64_t bits;
    uint64_t significand;
    int exponent, binary_exponent, scale, index, count = 0, exact_count = 1, decimal_position;
    int precision;
    if (tkui_core_number_is_empty(value))
    {
        *output = 0;
        return;
    }
    if (value < 0.0)
    {
        *output++ = '-';
        value = -value;
    }
    if (value == 0.0)
    {
        *output++ = '0';
        *output = 0;
        return;
    }
    memcpy(&bits, &value, sizeof(bits));
    binary_exponent = (int)((bits >> 52) & UINT64_C(0x7ff));
    significand = bits & UINT64_C(0x000fffffffffffff);
    if (binary_exponent)
    {
        significand |= UINT64_C(0x0010000000000000);
        binary_exponent -= 1075;
    }
    else
    {
        binary_exponent = -1074;
    }
    exact[0] = 0;
    for (index = 52; index >= 0; --index)
    {
        number_decimal_multiply(exact, &exact_count, 2, (int)((significand >> index) & 1));
    }
    scale = binary_exponent < 0 ? -binary_exponent : 0;
    while (binary_exponent < 0)
    {
        number_decimal_multiply(exact, &exact_count, 5, 0);
        ++binary_exponent;
    }
    while (binary_exponent > 0)
    {
        number_decimal_multiply(exact, &exact_count, 2, 0);
        --binary_exponent;
    }
    /* Choose the shortest rounded record that restores the original double. */
    for (precision = 1; precision <= 17; ++precision)
    {
        char candidate[40];
        number_parser parser;
        int position = 0;
        exponent = exact_count - scale - 1;
        count = number_round_digits(exact, exact_count, precision, digits, &exponent);
        candidate[position++] = digits[0];
        if (count > 1)
        {
            candidate[position++] = '.';
            for (index = 1; index < count; ++index)
            {
                candidate[position++] = digits[index];
            }
        }
        snprintf(candidate + position, sizeof(candidate) - (size_t)position, "e%d", exponent);
        parser.cursor = candidate;
        parser.decimal_separator = '.';
        parser.allow_expressions = 0;
        parser.has_error = 0;
        parser.recursion_depth = 0;
        if (number_parse_literal(&parser) == value && !parser.has_error)
        {
            break;
        }
    }
    while (count > 1 && digits[count - 1] == '0')
    {
        --count;
    }
    if (exponent >= 17 || exponent < -6)
    {
        int magnitude = exponent < 0 ? -exponent : exponent;
        *output++ = digits[0];
        if (count > 1)
        {
            *output++ = '.';
            for (index = 1; index < count; ++index)
            {
                *output++ = digits[index];
            }
        }
        *output++ = 'e';
        *output++ = exponent < 0 ? '-' : '+';
        if (magnitude >= 100)
        {
            *output++ = (char)('0' + magnitude / 100);
        }
        if (magnitude >= 10)
        {
            *output++ = (char)('0' + (magnitude / 10) % 10);
        }
        *output++ = (char)('0' + magnitude % 10);
    }
    else
    {
        decimal_position = exponent + 1;
        if (decimal_position <= 0)
        {
            *output++ = '0';
            *output++ = '.';
            while (decimal_position < 0)
            {
                *output++ = '0';
                ++decimal_position;
            }
            decimal_position = -1;
        }
        for (index = 0; index < count || index < decimal_position; ++index)
        {
            if (index == decimal_position)
            {
                *output++ = '.';
            }
            *output++ = index < count ? digits[index] : '0';
        }
    }
    *output = 0;
}

/**
 * @brief Parses limited ASCII input, saving the result on error.
 * @param text Borrowing string with zero, no more than 4096 bytes; NULL is rejected.
 * @param accepts_expression A non-zero value allows operations and parentheses.
 * @param value Output number, not NULL; empty input returns NaN, error saves value.
 * @return 1 if full, otherwise 0; no memory is allocated, no local is read.
 */
int tkui_core_number_parse(const char *text, int accepts_expression, double *value)
{
    number_parser parser;
    double parsed;
    size_t length;
    if (!text || !value)
    {
        return 0;
    }
    for (length = 0; text[length]; ++length)
    {
        if (length >= TKUI_NUMBER_TEXT_LIMIT || (unsigned char)text[length] >= 128)
        {
            return 0;
        }
    }
    parser.cursor = text;
    parser.decimal_separator = '.';
    parser.allow_expressions = accepts_expression;
    parser.has_error = 0;
    parser.recursion_depth = 0;
    number_skip_space(&parser);
    if (!*parser.cursor)
    {
        *value = tkui_core_number_empty();
        return 1;
    }
    parsed = number_parse_sum(&parser);
    number_skip_space(&parser);
    if (parser.has_error || *parser.cursor || !tkui_core_number_finite(parsed))
    {
        return 0;
    }
    *value = parsed;
    return 1;
}

/**
 * @brief Forms a canonical ASCII entry with a dot regardless of the current locale.
 * @param value A finite number or NaN for an empty string; Infinity is rejected.
 * @param text Output buffer or NULL for request size; memory belongs to the caller.
 * @param capacity The capacity of text in bytes, including zero; the small buffer is not changed.
 * @return Required capacity with zero, or 0 for Infinity; maximum 40 bytes.
 */
size_t tkui_core_number_format(double value, char *text, size_t capacity)
{
    char temporary[40];
    size_t required;
    if (!tkui_core_number_finite(value) && !tkui_core_number_is_empty(value))
    {
        return 0;
    }
    number_format_ascii(value, temporary);
    required = strlen(temporary) + 1;
    if (text && capacity >= required)
    {
        memcpy(text, temporary, required);
    }
    return required;
}
