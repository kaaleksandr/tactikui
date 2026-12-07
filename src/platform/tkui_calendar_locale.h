/** @file tkui_calendar_locale.h @brief A snapshot of Calendar system names without a global locale. */
#ifndef TACTIK_PLATFORM_CALENDAR_LOCALE_H
#define TACTIK_PLATFORM_CALENDAR_LOCALE_H
#include <tactik/core/tkui_calendar_model.h>
#include <tactik/core/tkui_datetime_text.h>

/** @brief A UTF-8-enabled snapshot; the system locale handle is not retained after creation. */
typedef struct tkui_calendar_locale tkui_calendar_locale;

/**
 * @brief Copy the Gregorian names and first day of the week from the selected system locale.
 * @param name Borrowing name up to 127 UTF-8 bytes; NULL/empty selects system locale. Windows
 *     accepts NLS names; Linux accepts the POSIX-defined names or language-region, converted to
 *     language_region.UTF-8. Missing explicit locale is rejected.
 * @param result Required possessive output; NULL on error, destroy required.
 * @return OK or ARGUMENT/MEMORY/FORMAT/PLATFORM; process/stream locale is not changed. All
 *     lines are copied, system resources are shut down until return.
 */
tkui_status tkui_calendar_locale_create(const char *name, tkui_calendar_locale **result);

/**
 * @brief Releases the snapshot of the names without changing the system settings.
 * @param locale The transferred ownership is either NULL; the pointer is invalid after the call.
 * @return No return value.
 */
void tkui_calendar_locale_destroy(tkui_calendar_locale *locale);

/**
 * @brief Reads the full or abbreviated name of the month.
 * @param locale Borrowed ready snapshot, not NULL.
 * @param month Number 1..12; other values are rejected.
 * @param abbreviated A non-zero value selects the shortened name.
 * @return Borrowed UTF-8 before destroy locale or NULL with invalid arguments.
 */
const char *tkui_calendar_locale_month(const tkui_calendar_locale *locale,
                                       int month,
                                       int abbreviated);

/**
 * @brief Reads the short name of the day of the week regardless of the order of the columns.
 * @param locale Borrowed ready snapshot, not NULL.
 * @param weekday Number 0=Monday..6=Sunday.
 * @return Borrowed UTF-8 before destroy locale or NULL with invalid arguments.
 */
const char *tkui_calendar_locale_weekday(const tkui_calendar_locale *locale, int weekday);

/**
 * @brief Returns the system first day of the week as resolved when the snapshot was created.
 * @param locale The borrowed ready snapshot is either NULL.
 * @return Number 0=Monday..6=Sunday; NULL returns Monday. Windows/glibc reads OS configuration;
 *     other POSIX libc uses Monday.
 */
int tkui_calendar_locale_first_weekday(const tkui_calendar_locale *locale);

/**
 * @brief Forms the month, year or decade heading without changing the model.
 * @param locale Borrowed ready snapshot, not NULL.
 * @param state Borrowed model with valid year/month/view, not NULL.
 * @param buffer Non-intersecting UTF-8 or NULL output for size request.
 * @param capacity Capacity in bytes with zero; if NULL the buffer is ignored.
 * @return Required capacity with zero; zero if arguments are incorrect. Short buffer is kept;
 *     no memory is allocated, no system resources are read.
 */
size_t tkui_calendar_locale_title(const tkui_calendar_locale *locale,
                                  const tkui_calendar_state *state,
                                  char *buffer,
                                  size_t capacity);

/**
 * @brief Creates a caption today with the old ru/en prefix and shortened month.
 * @param locale Borrowed ready snapshot, not NULL.
 * @param today A valid local Gregorian date of the clock adapter.
 * @param buffer Non-intersecting UTF-8 or NULL output for size request.
 * @param capacity Capacity in bytes with zero; if NULL the buffer is ignored.
 * @return The required capacity with zero; zero if the arguments are incorrect. Short buffer is
 *     kept; no memory is allocated, clock and locale are not read.
 */
size_t tkui_calendar_locale_today(const tkui_calendar_locale *locale,
                                  tkui_date today,
                                  char *buffer,
                                  size_t capacity);

/**
 * @brief Returns the order of the numeric parts of the date in the selected locale.
 * @param locale The borrowed ready snapshot is either NULL.
 * @return MDY/DMY/YMD; NULL selects MDY. Windows reads IDATE, POSIX - D_FMT. Unknown POSIX
 *     template uses MDY with a "/" delimiter.
 */
tkui_datetime_date_order tkui_calendar_locale_date_order(const tkui_calendar_locale *locale);

/**
 * @brief Reads the copied daylight saving time.
 * @param locale Borrowed ready snapshot, not NULL.
 * @param period Zero for AM, one for PM; other values are ignored.
 * @return Borrowing UTF-8 string before destroy or NULL on error; empty system symbols are
 *     replaced with AM/PM. System resources and memory are not used.
 */
const char *tkui_calendar_locale_period(const tkui_calendar_locale *locale, int period);

/**
 * @brief Forms the date pickers caption from the copied system locale data.
 * @param locale Borrowed snapshot, not NULL; not changed.
 * @param date Existing Gregorian date 0001..9999.
 * @param fields TKUI_DATE_FIELD_* is not an empty mask; ALL is used for CalendarDatePicker.
 * @param buffer Non-intersecting UTF-8 or NULL output for size request.
 * @param capacity The buffer capacity in bytes with zero; NULL is ignored.
 * @return Required capacity with zero; zero if incorrect. Short buffer is kept, memory and
 *     system resources are not used. Partial date uses the full month name. Different POSIX
 *     separators are normalized to '/'; template suffixes are not output.
 */
size_t tkui_calendar_locale_date_text(const tkui_calendar_locale *locale,
                                      tkui_date date,
                                      unsigned fields,
                                      char *buffer,
                                      size_t capacity);

/**
 * @brief Forms a time caption of the pickers with the period from the locale snapshot.
 * @param locale Borrowed snapshot, not NULL; not changed.
 * @param time Local time hour=0..23/minute=0..59, no rounding to the nearest step.
 * @param format TKUI_CLOCK_12_HOUR or TKUI_CLOCK_24_HOUR.
 * @param buffer Non-intersecting UTF-8 or NULL output for size request.
 * @param capacity The buffer capacity in bytes with zero; NULL is ignored.
 * @return Required capacity with zero; zero if incorrect. Short buffer is saved, memory, clock
 *     and system resources are not used.
 */
size_t tkui_calendar_locale_time_text(const tkui_calendar_locale *locale,
                                      tkui_time time,
                                      tkui_clock_format format,
                                      char *buffer,
                                      size_t capacity);
#endif
