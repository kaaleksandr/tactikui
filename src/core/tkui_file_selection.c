/** @file tkui_file_selection.c @brief Independent paths and strict conversion of the results of the dialogue. */
#include "tkui_file_selection.h"
#include "tactik/tkui_unicode.h"
#include <stdint.h>
#include <string.h>

/**
 * @brief Releases the classic path of the result and reset its metadata.
 * @param selection Null or previously obtained possessive result; NULL is allowed.
 * @return Nothing returns; re-cleaning is safe.
 */
void tkui_file_selection_clear(tkui_file_selection *selection)
{
    size_t index;
    if (selection)
    {
        for (index = 0; index < selection->path_count; ++index)
        {
            tkui_free(selection->paths[index]);
        }
        tkui_free(selection->paths);
        memset(selection, 0, sizeof(*selection));
    }
}

/**
 * @brief Frees the UTF-8 path of the result and reset its metadata.
 * @param selection Null or previously obtained possessive result; NULL is allowed.
 * @return Nothing returns; re-cleaning is safe.
 */
void tkui_file_selection_clear_utf8(tkui_file_selection_utf8 *selection)
{
    size_t index;
    if (selection)
    {
        for (index = 0; index < selection->path_count; ++index)
        {
            tkui_free(selection->paths[index]);
        }
        tkui_free(selection->paths);
        memset(selection, 0, sizeof(*selection));
    }
}

/**
 * @brief Copy all classic paths to UTF-8 until the previous result is released.
 * @param source Borrowing result with strict Unicode; not NULL.
 * @param result Null or previously possessed UTF-8 result; not NULL.
 * @return OK, ARGUMENT or MEMORY; if error, the result is not changed.
 */
tkui_status tkui_file_selection_to_utf8(const tkui_file_selection *source,
                                        tkui_file_selection_utf8 *result)
{
    tkui_file_selection_utf8 next = { 0 };
    size_t index;
    if (!source || !result || (source->path_count && !source->paths))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (source->path_count > SIZE_MAX / sizeof(*next.paths))
    {
        return TKUI_ERROR_MEMORY;
    }
    /* A late Unicode error takes precedence over a failure of the first allocation. */
    for (index = 0; index < source->path_count; ++index)
    {
        if (!tkui_wide_to_utf8(source->paths[index], NULL, 0))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    if (source->path_count)
    {
        next.paths = (char **)tkui_alloc(source->path_count * sizeof(*next.paths));
        if (!next.paths)
        {
            return TKUI_ERROR_MEMORY;
        }
        memset(next.paths, 0, source->path_count * sizeof(*next.paths));
    }
    next.path_count = source->path_count;
    next.filter_index = source->filter_index;
    for (index = 0; index < source->path_count; ++index)
    {
        size_t bytes = tkui_wide_to_utf8(source->paths[index], NULL, 0);
        next.paths[index] = (char *)tkui_alloc(bytes);
        if (!next.paths[index])
        {
            tkui_file_selection_clear_utf8(&next);
            return TKUI_ERROR_MEMORY;
        }
        tkui_wide_to_utf8(source->paths[index], next.paths[index], bytes);
    }
    tkui_file_selection_clear_utf8(result);
    *result = next;
    return TKUI_OK;
}

/**
 * @brief Copy all UTF-8 paths to the platform wchar_t before replacing the result.
 * @param source Borrowing result with strict UTF-8; not NULL.
 * @param result Null or previously possessed classic result; not NULL.
 * @return OK, ARGUMENT or MEMORY; if error, the result is not changed.
 */
tkui_status tkui_file_selection_to_wide(const tkui_file_selection_utf8 *source,
                                        tkui_file_selection *result)
{
    tkui_file_selection next = { 0 };
    size_t index;
    if (!source || !result || (source->path_count && !source->paths))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (source->path_count > SIZE_MAX / sizeof(*next.paths))
    {
        return TKUI_ERROR_MEMORY;
    }
    for (index = 0; index < source->path_count; ++index)
    {
        size_t count = tkui_utf8_to_wide(source->paths[index], NULL, 0);
        if (!count)
        {
            return TKUI_ERROR_ARGUMENT;
        }
        if (count > SIZE_MAX / sizeof(wchar_t))
        {
            return TKUI_ERROR_MEMORY;
        }
    }
    if (source->path_count)
    {
        next.paths = (wchar_t **)tkui_alloc(source->path_count * sizeof(*next.paths));
        if (!next.paths)
        {
            return TKUI_ERROR_MEMORY;
        }
        memset(next.paths, 0, source->path_count * sizeof(*next.paths));
    }
    next.path_count = source->path_count;
    next.filter_index = source->filter_index;
    for (index = 0; index < source->path_count; ++index)
    {
        size_t count = tkui_utf8_to_wide(source->paths[index], NULL, 0);
        next.paths[index] = (wchar_t *)tkui_alloc(count * sizeof(wchar_t));
        if (!next.paths[index])
        {
            tkui_file_selection_clear(&next);
            return TKUI_ERROR_MEMORY;
        }
        tkui_utf8_to_wide(source->paths[index], next.paths[index], count);
    }
    tkui_file_selection_clear(result);
    *result = next;
    return TKUI_OK;
}
