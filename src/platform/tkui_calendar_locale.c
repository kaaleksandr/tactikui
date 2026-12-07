/** @file tkui_calendar_locale.c @brief NLS/POSIX adapter for Gregorian UTF-8 calendar names. */
#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "tkui_calendar_locale.h"
#include <tactik/core/tkui_date.h>
#include <tactik/tkui_unicode.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <errno.h>
#include <iconv.h>
#include <langinfo.h>
#include <locale.h>
#endif

/** @brief Copies of Calendar/pickers names and layout; system pointers are not preserved. */
struct tkui_calendar_locale
{
    char months[12][256], abbreviated[12][256], weekdays[7][256];
    char prefix[32];
    char periods[2][256], date_separator[64];
    tkui_datetime_date_order date_order;
    int first_weekday;
};

/**
 * @brief Selects the old ru/en prefix; other languages display only the date.
 * @param locale A snapshot that can be changed, not NULL.
 * @param language Borrowing ISO/POSIX language name, not NULL.
 * @return Returns nothing; writes only a limited static string.
 */
static void calendar_locale_prefix(tkui_calendar_locale *locale, const char *language)
{
    const char *prefix = "";
    if ((language[0] == 'r' && language[1] == 'u') || (language[0] == 'e' && language[1] == 'n'))
    {
        char separator = language[2];
        if (!separator || separator == '_' || separator == '-' || separator == '.')
        {
            prefix = language[0] == 'r' ? "Сегодня: " : "Today: ";
        }
    }
    memcpy(locale->prefix, prefix, strlen(prefix) + 1);
}

#ifdef _WIN32
/**
 * @brief Copy the numeric date and time of day settings from the NLS to the UTF-8 snapshot.
 * @param locale A snapshot to be modified, not NULL; previous settings are overwritten.
 * @param name The NLS borrowed name or LOCALE_NAME_USER_DEFAULT.
 * @return OK or FORMAT/PLATFORM; no strings are intersected, no system pointers are saved.
 */
static tkui_status calendar_nls_datetime(tkui_calendar_locale *locale, const WCHAR *name)
{
    WCHAR value[256];
    DWORD order;
    size_t required;
    int period;
    if (!GetLocaleInfoEx(name,
                         LOCALE_IDATE | LOCALE_RETURN_NUMBER,
                         (WCHAR *)&order,
                         sizeof(order) / sizeof(WCHAR)) ||
        order > 2 || !GetLocaleInfoEx(name, LOCALE_SDATE, value, 256))
    {
        return TKUI_ERROR_PLATFORM;
    }
    locale->date_order = (tkui_datetime_date_order)order;
    required = tkui_wide_to_utf8(value, locale->date_separator, sizeof(locale->date_separator));
    if (!required || required > sizeof(locale->date_separator))
    {
        return TKUI_ERROR_FORMAT;
    }
    for (period = 0; period < 2; ++period)
    {
        if (!GetLocaleInfoEx(name, period ? LOCALE_S2359 : LOCALE_S1159, value, 256))
        {
            return TKUI_ERROR_PLATFORM;
        }
        required =
            tkui_wide_to_utf8(value, locale->periods[period], sizeof(locale->periods[period]));
        if (!required || required > sizeof(locale->periods[period]))
        {
            return TKUI_ERROR_FORMAT;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Copy the Gregorian name of the NLS to a restricted UTF-8 string.
 * @param name The borrowed NLS name, or LOCALE_NAME_USER_DEFAULT, is not retained.
 * @param type CAL_SMONTHNAME/CAL_SABBREVMONTHNAME.
 * @param output Required array of 256 bytes.
 * @return OK or PLATFORM/FORMAT without string break.
 */
static tkui_status calendar_nls_month(const WCHAR *name, CALTYPE type, char *output)
{
    WCHAR value[256];
    size_t required;
    if (!GetCalendarInfoEx(name, CAL_GREGORIAN, NULL, type, value, 256, NULL))
    {
        return TKUI_ERROR_PLATFORM;
    }
    required = tkui_wide_to_utf8(value, output, 256);
    return required && required <= 256 ? TKUI_OK : TKUI_ERROR_FORMAT;
}

/**
 * @brief Copy the Calendar name and caption pickers settings without changing the NLS.
 * @param locale An empty, non-NULL, modifiable snapshot.
 * @param name Borrowed validated UTF-8 name or NULL/empty for system.
 * @return OK or ARGUMENT/FORMAT/PLATFORM; system pointers are not retained.
 */
static tkui_status calendar_locale_read(tkui_calendar_locale *locale, const char *name)
{
    WCHAR wide[LOCALE_NAME_MAX_LENGTH], value[256];
    const WCHAR *selected = LOCALE_NAME_USER_DEFAULT;
    DWORD first = 0;
    int index;
    size_t required;
    tkui_status status = TKUI_OK;
    if (name && *name)
    {
        required = tkui_utf8_to_wide(name, wide, LOCALE_NAME_MAX_LENGTH);
        if (!required || required > LOCALE_NAME_MAX_LENGTH || !IsValidLocaleName(wide))
        {
            return TKUI_ERROR_ARGUMENT;
        }
        selected = wide;
    }
    for (index = 0; status == TKUI_OK && index < 12; ++index)
    {
        status = calendar_nls_month(selected, CAL_SMONTHNAME1 + index, locale->months[index]);
        if (status == TKUI_OK)
        {
            status = calendar_nls_month(
                selected, CAL_SABBREVMONTHNAME1 + index, locale->abbreviated[index]);
        }
    }
    for (index = 0; status == TKUI_OK && index < 7; ++index)
    {
        if (!GetLocaleInfoEx(selected, LOCALE_SSHORTESTDAYNAME1 + index, value, 256))
        {
            return TKUI_ERROR_PLATFORM;
        }
        required = tkui_wide_to_utf8(value, locale->weekdays[index], 256);
        if (!required || required > 256)
        {
            return TKUI_ERROR_FORMAT;
        }
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!GetLocaleInfoEx(selected,
                         LOCALE_IFIRSTDAYOFWEEK | LOCALE_RETURN_NUMBER,
                         (WCHAR *)&first,
                         sizeof(first) / sizeof(WCHAR)) ||
        first > 6 || !GetLocaleInfoEx(selected, LOCALE_SISO639LANGNAME, value, 256))
    {
        return TKUI_ERROR_PLATFORM;
    }
    locale->first_weekday = (int)first;
    {
        char language[256];
        required = tkui_wide_to_utf8(value, language, sizeof(language));
        if (!required || required > sizeof(language))
        {
            return TKUI_ERROR_FORMAT;
        }
        calendar_locale_prefix(locale, language);
    }
    return calendar_nls_datetime(locale, selected);
}
#else
/**
 * @brief Specifies the order and common separator of the numeric parts of a date in the POSIX UTF-8 format.
 * @param locale A changeable snapshot, not NULL; initial MDY and "/" layout.
 * @param pattern Borrowed UTF-8 pattern D_FMT, not NULL; system pointers are not retained.
 * @return Returns nothing; unknown orders/patterns leave MDY and "/". Different separators are
 *     normalized to "/", I/O modifiers are allowed.
 */
static void calendar_posix_date_pattern(tkui_calendar_locale *locale, const char *pattern)
{
    int fields[3], count = 0;
    const char *cursor = pattern, *previous_end = NULL;
    char separator[64] = { 0 };
    int common_separator = 1;
    locale->date_order = TKUI_DATETIME_MDY;
    strcpy(locale->date_separator, "/");
    while (*cursor && count < 3)
    {
        const char *start;
        int field = -1, index;
        if (*cursor++ != '%')
        {
            continue;
        }
        start = cursor - 1;
        if (*cursor == 'E' || *cursor == 'O')
        {
            ++cursor;
        }
        if (!*cursor)
        {
            break;
        }
        if (*cursor == 'D' || *cursor == 'F')
        {
            /* These standard abbreviations specify all three parts without the remaining specifiers. */
            locale->date_order = *cursor == 'F' ? TKUI_DATETIME_YMD : TKUI_DATETIME_MDY;
            strcpy(locale->date_separator, *cursor == 'F' ? "-" : "/");
            return;
        }
        if (*cursor == 'd' || *cursor == 'e')
        {
            field = 0;
        }
        else if (*cursor == 'm' || *cursor == 'b' || *cursor == 'B' || *cursor == 'h')
        {
            field = 1;
        }
        else if (*cursor == 'y' || *cursor == 'Y')
        {
            field = 2;
        }
        ++cursor;
        if (field < 0)
        {
            continue;
        }
        for (index = 0; index < count && fields[index] != field; ++index)
        {
        }
        if (index != count)
        {
            continue;
        }
        if (previous_end)
        {
            size_t length = (size_t)(start - previous_end);
            if (length >= sizeof(separator) || memchr(previous_end, '%', length))
            {
                common_separator = 0;
            }
            else if (count == 1)
            {
                memcpy(separator, previous_end, length);
                separator[length] = 0;
            }
            else if (length != strlen(separator) || memcmp(separator, previous_end, length))
            {
                common_separator = 0;
            }
        }
        fields[count++] = field;
        previous_end = cursor;
    }
    if (count == 3)
    {
        if (fields[0] == 0 && fields[1] == 1 && fields[2] == 2)
        {
            locale->date_order = TKUI_DATETIME_DMY;
        }
        else if (fields[0] == 2 && fields[1] == 1 && fields[2] == 0)
        {
            locale->date_order = TKUI_DATETIME_YMD;
        }
        else if (fields[0] != 1 || fields[1] != 0 || fields[2] != 2)
        {
            return;
        }
        if (common_separator)
        {
            strcpy(locale->date_separator, separator);
        }
    }
}

/**
 * @brief Converts the system LC_TIME string to UTF-8 without changing the locale of the stream/process.
 * @param converter Open iconv from the encoding selected LC_TIME in UTF-8.
 * @param input Borrowing string nl_langinfo_l to freelocale, not NULL.
 * @param output Required array of 256 bytes.
 * @return OK or FORMAT/PLATFORM; the string is never intersected.
 */
static tkui_status calendar_posix_text(iconv_t converter, const char *input, char *output)
{
    char *source = (char *)input, *destination = output;
    size_t remaining = strlen(input), available = 255;
    if (iconv(converter, NULL, NULL, NULL, NULL) == (size_t)-1 ||
        iconv(converter, &source, &remaining, &destination, &available) == (size_t)-1 ||
        iconv(converter, NULL, NULL, &destination, &available) == (size_t)-1)
    {
        return errno == E2BIG || errno == EILSEQ || errno == EINVAL ? TKUI_ERROR_FORMAT
                                                                    : TKUI_ERROR_PLATFORM;
    }
    *destination = 0;
    return tkui_utf8_validate(output) ? TKUI_OK : TKUI_ERROR_FORMAT;
}

/**
 * @brief Copies the Calendar names and layout pickers from a separate POSIX locale object.
 * @param locale An empty, non-NULL, modifiable snapshot.
 * @param name A borrowed validated name or NULL/empty for the user environment.
 * @return OK or ARGUMENT/MEMORY/FORMAT/PLATFORM; setlocale/uselocale are not called.
 */
static tkui_status calendar_locale_read(tkui_calendar_locale *locale, const char *name)
{
    char normalized[144];
    locale_t selected;
    iconv_t converter;
    const char *codeset, *language;
    tkui_status status = TKUI_OK;
    int index;
    if (name && *name)
    {
        size_t length = strlen(name), position;
        int suffix = 0;
        for (position = 0; position <= length; ++position)
        {
            if (name[position] == '.' || name[position] == '@')
            {
                suffix = 1;
            }
            normalized[position] = !suffix && name[position] == '-' ? '_' : name[position];
        }
        if (!strchr(normalized, '.') && strcmp(normalized, "C") && strcmp(normalized, "POSIX"))
        {
            strcat(normalized, ".UTF-8");
        }
        name = normalized;
    }
    selected = newlocale(LC_TIME_MASK | LC_CTYPE_MASK, name ? name : "", (locale_t)0);
    if (!selected)
    {
        return errno == ENOMEM ? TKUI_ERROR_MEMORY : TKUI_ERROR_ARGUMENT;
    }
#ifdef __GLIBC__
    codeset = nl_langinfo_l(_NL_TIME_CODESET, selected);
    language = nl_langinfo_l(_NL_LOCALE_NAME(LC_TIME), selected);
#else
    codeset = nl_langinfo_l(CODESET, selected);
    language = name ? name : "";
#endif
    converter = iconv_open("UTF-8", codeset);
    if (converter == (iconv_t)-1)
    {
        int failure = errno;
        freelocale(selected);
        return failure == ENOMEM ? TKUI_ERROR_MEMORY : TKUI_ERROR_PLATFORM;
    }
    calendar_locale_prefix(locale, language);
    for (index = 0; status == TKUI_OK && index < 12; ++index)
    {
        const char *month = nl_langinfo_l(MON_1 + index, selected);
#ifdef ALTMON_1
        const char *standalone = nl_langinfo_l(ALTMON_1 + index, selected);
        if (*standalone)
        {
            month = standalone;
        }
#endif
        status = calendar_posix_text(converter, month, locale->months[index]);
        if (status == TKUI_OK)
        {
            status = calendar_posix_text(
                converter, nl_langinfo_l(ABMON_1 + index, selected), locale->abbreviated[index]);
        }
    }
    for (index = 0; status == TKUI_OK && index < 7; ++index)
    {
        status = calendar_posix_text(
            converter, nl_langinfo_l(ABDAY_1 + (index + 1) % 7, selected), locale->weekdays[index]);
    }
#ifdef __GLIBC__
    {
        /* glibc returns WORD as the pointer value, BYTE as the single-byte address. */
        uint32_t anchor = (uint32_t)(uintptr_t)nl_langinfo_l(_NL_TIME_WEEK_1STDAY, selected);
        const unsigned char *first =
            (const unsigned char *)nl_langinfo_l(_NL_TIME_FIRST_WEEKDAY, selected);
        tkui_date date = { (int)(anchor / 10000), (int)(anchor / 100 % 100), (int)(anchor % 100) };
        int ordinal = tkui_core_date_ordinal(date);
        if (ordinal && *first >= 1 && *first <= 7)
        {
            locale->first_weekday = ((ordinal - 1) % 7 + *first - 1) % 7;
        }
    }
#endif
    if (status == TKUI_OK)
    {
        char pattern[256];
        status = calendar_posix_text(converter, nl_langinfo_l(D_FMT, selected), pattern);
        if (status == TKUI_OK)
        {
            calendar_posix_date_pattern(locale, pattern);
        }
    }
    for (index = 0; status == TKUI_OK && index < 2; ++index)
    {
        status = calendar_posix_text(
            converter, nl_langinfo_l(index ? PM_STR : AM_STR, selected), locale->periods[index]);
    }
    iconv_close(converter);
    freelocale(selected);
    return status;
}
#endif

tkui_status tkui_calendar_locale_create(const char *name, tkui_calendar_locale **result)
{
    tkui_calendar_locale *locale;
    tkui_status status;
    size_t length = 0;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (name)
    {
        while (length < 128 && name[length])
        {
            ++length;
        }
        if (length == 128 || !tkui_utf8_validate(name))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    locale = (tkui_calendar_locale *)tkui_alloc(sizeof(*locale));
    if (!locale)
    {
        return TKUI_ERROR_MEMORY;
    }
    status = calendar_locale_read(locale, name);
    if (status != TKUI_OK)
    {
        tkui_free(locale);
        return status;
    }
    /* Some locales do not have a day period; the popup should still distinguish between AM and PM. */
    if (!locale->periods[0][0])
    {
        memcpy(locale->periods[0], "AM", 3);
    }
    if (!locale->periods[1][0])
    {
        memcpy(locale->periods[1], "PM", 3);
    }
    *result = locale;
    return TKUI_OK;
}

void tkui_calendar_locale_destroy(tkui_calendar_locale *locale)
{
    tkui_free(locale);
}

const char *tkui_calendar_locale_month(const tkui_calendar_locale *locale,
                                       int month,
                                       int abbreviated)
{
    if (!locale || month < 1 || month > 12)
    {
        return NULL;
    }
    return abbreviated ? locale->abbreviated[month - 1] : locale->months[month - 1];
}

const char *tkui_calendar_locale_weekday(const tkui_calendar_locale *locale, int weekday)
{
    return locale && weekday >= 0 && weekday < 7 ? locale->weekdays[weekday] : NULL;
}

int tkui_calendar_locale_first_weekday(const tkui_calendar_locale *locale)
{
    return locale ? locale->first_weekday : 0;
}

/**
 * @brief Copy the complete prepared caption with a short buffer.
 * @param text Borrowed UTF-8 restricted string, not NULL.
 * @param buffer Non-intersecting output or NULL for size request.
 * @param capacity The output capacity in bytes with zero; ignored for NULL.
 * @return Required capacity with zero; no memory is allocated.
 */
static size_t calendar_locale_copy(const char *text, char *buffer, size_t capacity)
{
    size_t required = strlen(text) + 1;
    if (buffer && capacity >= required)
    {
        memcpy(buffer, text, required);
    }
    return required;
}

size_t tkui_calendar_locale_title(const tkui_calendar_locale *locale,
                                  const tkui_calendar_state *state,
                                  char *buffer,
                                  size_t capacity)
{
    char text[512];
    if (!locale || !state || state->year < 1 || state->year > 9999 || state->month < 1 ||
        state->month > 12 || state->view < TKUI_CALENDAR_DAYS || state->view > TKUI_CALENDAR_YEARS)
    {
        return 0;
    }
    if (state->view == TKUI_CALENDAR_DAYS)
    {
        snprintf(text, sizeof(text), "%s %d", locale->months[state->month - 1], state->year);
    }
    else if (state->view == TKUI_CALENDAR_MONTHS)
    {
        snprintf(text, sizeof(text), "%d", state->year);
    }
    else
    {
        int first = state->year / 10 * 10, last = first + 9;
        if (first < 1)
        {
            first = 1;
        }
        if (last > 9999)
        {
            last = 9999;
        }
        snprintf(text, sizeof(text), "%d – %d", first, last);
    }
    return calendar_locale_copy(text, buffer, capacity);
}

size_t tkui_calendar_locale_today(const tkui_calendar_locale *locale,
                                  tkui_date today,
                                  char *buffer,
                                  size_t capacity)
{
    char text[512];
    if (!locale || !tkui_core_date_valid(today))
    {
        return 0;
    }
    snprintf(text,
             sizeof(text),
             "%s%d %s %d",
             locale->prefix,
             today.day,
             locale->abbreviated[today.month - 1],
             today.year);
    return calendar_locale_copy(text, buffer, capacity);
}

tkui_datetime_date_order tkui_calendar_locale_date_order(const tkui_calendar_locale *locale)
{
    return locale ? locale->date_order : TKUI_DATETIME_MDY;
}

const char *tkui_calendar_locale_period(const tkui_calendar_locale *locale, int period)
{
    return locale && period >= 0 && period <= 1 ? locale->periods[period] : NULL;
}

size_t tkui_calendar_locale_date_text(const tkui_calendar_locale *locale,
                                      tkui_date date,
                                      unsigned fields,
                                      char *buffer,
                                      size_t capacity)
{
    if (!locale || !tkui_core_date_valid(date))
    {
        return 0;
    }
    return tkui_core_datetime_date_text(date,
                                        fields,
                                        locale->date_order,
                                        locale->date_separator,
                                        locale->months[date.month - 1],
                                        buffer,
                                        capacity);
}

size_t tkui_calendar_locale_time_text(const tkui_calendar_locale *locale,
                                      tkui_time time,
                                      tkui_clock_format format,
                                      char *buffer,
                                      size_t capacity)
{
    if (!locale || time.hour < 0 || time.hour > 23)
    {
        return 0;
    }
    return tkui_core_datetime_time_text(
        time, format, locale->periods[time.hour / 12], buffer, capacity);
}
