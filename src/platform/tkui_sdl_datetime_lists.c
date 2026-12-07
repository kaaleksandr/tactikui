/** @file tkui_sdl_datetime_lists.c @brief The dominant projection of working lists of date and time. */
#include "tkui_sdl_datetime_lists.h"
#include <stdio.h>

/**
 * @brief Tests the working value against general projections before allocating resources.
 * @param options Fully assigned inputs with non-empty model pointers, not NULL.
 * @param ranges Mandatory output of three ranges; date is represented with step one.
 * @return Unit for the permissible type/mask/working value, otherwise zero.
 */
static int lists_ranges(const tkui_sdl_datetime_lists_options *options,
                        tkui_datetime_time_range ranges[3])
{
    int field;
    if (options->kind == TKUI_DATE_PICKER)
    {
        unsigned mask = options->datetime->date_fields;
        if (!mask || (mask & ~(unsigned)TKUI_DATE_FIELD_ALL))
        {
            return 0;
        }
        for (field = 0; field < 3; ++field)
        {
            tkui_datetime_field_range range;
            if (!tkui_core_datetime_date_field_range(
                    options->calendar, options->date, (tkui_datetime_date_field)field, &range))
            {
                return 0;
            }
            ranges[field] =
                (tkui_datetime_time_range){ range.first, range.last, range.selected, 1 };
        }
        return 1;
    }
    if (options->kind != TKUI_TIME_PICKER)
    {
        return 0;
    }
    for (field = 0; field < 3; ++field)
    {
        if (!tkui_core_datetime_time_field_range(
                options->datetime, options->time, (tkui_datetime_time_field)field, &ranges[field]))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Fills one custom UTF-8 list with captions of the valid range.
 * @param lists A partially created image with its own locale, not NULL.
 * @param field Part index 0..2 of the appropriate type.
 * @param range A checked non-empty inclusion range with a positive step, not NULL.
 * @return OK or memory/format error; partial list remains available to destroy.
 */
static tkui_status lists_fill(tkui_sdl_datetime_lists *lists,
                              int field,
                              const tkui_datetime_time_range *range)
{
    int value;
    tkui_combo_model *model = &lists->fields[field];
    lists->first[field] = range->first;
    lists->step[field] = range->step;
    lists->selected[field] = (range->selected - range->first) / range->step;
    for (value = range->first; value <= range->last; value += range->step)
    {
        char number[16];
        const char *text;
        tkui_status status;
        if (lists->kind == TKUI_DATE_PICKER && field == TKUI_DATETIME_MONTH)
        {
            text = tkui_calendar_locale_month(lists->locale, value, 0);
        }
        else if (lists->kind == TKUI_TIME_PICKER && field == TKUI_DATETIME_PERIOD)
        {
            text = tkui_calendar_locale_period(lists->locale, value);
        }
        else
        {
            /* After general verification, the highest number is the year 9999; there is no truncation here. */
            int written = snprintf(
                number,
                sizeof(number),
                lists->kind == TKUI_DATE_PICKER && field == TKUI_DATETIME_YEAR ? "%04d" : "%02d",
                value);
            if (written < 0 || (size_t)written >= sizeof(number))
            {
                return TKUI_ERROR_FORMAT;
            }
            text = number;
        }
        if (!text)
        {
            return TKUI_ERROR_FORMAT;
        }
        status = tkui_core_combo_model_insert(model, model->count, text, NULL);
        if (status != TKUI_OK)
        {
            return status;
        }
    }
    return TKUI_OK;
}

/**
 * @brief Selects the order of visible parts, while maintaining permanent indexes of hidden lists.
 * @param lists Live snapshot with locale, not NULL.
 * @param datetime Borrowed checked mask and format settings, not NULL.
 * @return Returns nothing; visible parts from one to three.
 */
static void lists_order(tkui_sdl_datetime_lists *lists, const tkui_datetime_state *datetime)
{
    static const int date_order[3][3] = { { 1, 2, 0 }, { 2, 1, 0 }, { 0, 1, 2 } };
    static const unsigned date_masks[3] = { TKUI_DATE_FIELD_YEAR,
                                            TKUI_DATE_FIELD_MONTH,
                                            TKUI_DATE_FIELD_DAY };
    int index;
    if (lists->kind == TKUI_DATE_PICKER)
    {
        tkui_datetime_date_order order = tkui_calendar_locale_date_order(lists->locale);
        for (index = 0; index < 3; ++index)
        {
            int field = date_order[order][index];
            if (datetime->date_fields & date_masks[field])
            {
                lists->order[lists->count++] = field;
            }
        }
    }
    else
    {
        lists->count = datetime->clock == TKUI_CLOCK_12_HOUR ? 3 : 2;
        for (index = 0; index < lists->count; ++index)
        {
            lists->order[index] = index;
        }
    }
}

tkui_status tkui_sdl_datetime_lists_create(const tkui_sdl_datetime_lists_options *options,
                                           tkui_sdl_datetime_lists **result)
{
    tkui_datetime_time_range ranges[3];
    tkui_sdl_datetime_lists *lists;
    tkui_status status;
    int field;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (!options || !options->calendar || !options->datetime || !lists_ranges(options, ranges))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    lists = (tkui_sdl_datetime_lists *)tkui_alloc(sizeof(*lists));
    if (!lists)
    {
        return TKUI_ERROR_MEMORY;
    }
    lists->kind = options->kind;
    lists->date = options->date;
    lists->time = options->time;
    if (lists->kind == TKUI_TIME_PICKER)
    {
        /* The working copy displayed is the rounded selected minute item. */
        lists->time.minute = ranges[TKUI_DATETIME_MINUTE].selected;
    }
    status = tkui_calendar_locale_create(options->locale, &lists->locale);
    for (field = 0; field < 3 && status == TKUI_OK; ++field)
    {
        tkui_core_combo_model_init(&lists->fields[field]);
        status = lists_fill(lists, field, &ranges[field]);
    }
    if (status != TKUI_OK)
    {
        tkui_sdl_datetime_lists_destroy(lists);
        return status;
    }
    lists_order(lists, options->datetime);
    *result = lists;
    return TKUI_OK;
}

void tkui_sdl_datetime_lists_destroy(tkui_sdl_datetime_lists *lists)
{
    if (lists)
    {
        int field;
        for (field = 0; field < 3; ++field)
        {
            tkui_core_combo_model_dispose(&lists->fields[field]);
        }
        tkui_calendar_locale_destroy(lists->locale);
        tkui_free(lists);
    }
}
