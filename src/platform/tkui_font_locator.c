/** @file tkui_font_locator.c @brief C99 directory contract, Unicode and name/path ownership. */
#include "tkui_font_locator_internal.h"
#include <string.h>

/**
 * @brief Limits the request to system calls, including a list of required Unicode scalars.
 * @param request Borrowed request or NULL.
 * @return 1 for valid request, otherwise 0; NULL/empty family is allowed.
 */
int tkui_font_request_valid(const tkui_font_request *request)
{
    size_t index, bytes = 0;
    if (!request || request->weight < 0 || request->weight > 1000 || request->italic < 0 ||
        request->italic > 1 || request->count > 64 || (request->count && !request->codepoints))
    {
        return 0;
    }
    if (request->family)
    {
        while (bytes <= 256 && request->family[bytes])
        {
            ++bytes;
        }
        if (bytes > 256 || !tkui_utf8_validate(request->family))
        {
            return 0;
        }
    }
    for (index = 0; index < request->count; ++index)
    {
        uint32_t scalar = request->codepoints[index];
        if (scalar > 0x10ffffu || (scalar >= 0xd800u && scalar <= 0xdfffu))
        {
            return 0;
        }
    }
    return 1;
}

/**
 * @brief Creates an independent result without saving the system provider pointers.
 * @param path Borrowed UTF-8 path with zero; not NULL.
 * @param face_index Index from 0 to 65535; other values give UNSUPPORTED.
 * @param result Required output pointer. Receives an owned object on success or NULL on error.
 * @return OK, ARGUMENT, FORMAT, MEMORY or UNSUPPORTED; previous objects are not affected.
 */
tkui_status tkui_font_match_copy(const char *path, int face_index, tkui_font_match **result)
{
    tkui_font_match *match;
    size_t bytes = 0;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    if (face_index < 0 || face_index > 65535)
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    if (!path)
    {
        return TKUI_ERROR_FORMAT;
    }
    while (bytes <= 131072 && path[bytes])
    {
        ++bytes;
    }
    if (!bytes || bytes > 131072 || !tkui_utf8_validate(path))
    {
        return TKUI_ERROR_FORMAT;
    }
    match = (tkui_font_match *)tkui_alloc(sizeof(*match));
    if (!match)
    {
        return TKUI_ERROR_MEMORY;
    }
    match->path = (char *)tkui_alloc(bytes + 1);
    if (!match->path)
    {
        tkui_free(match);
        return TKUI_ERROR_MEMORY;
    }
    memcpy(match->path, path, bytes + 1);
    match->face_index = face_index;
    *result = match;
    return TKUI_OK;
}

/**
 * @brief Releases its own path and result without referring to a directory or file.
 * @param match The result to be passed is either NULL.
 * @return It returns nothing; the already open font/layout continues to live independently.
 */
void tkui_font_match_destroy(tkui_font_match *match)
{
    if (match)
    {
        tkui_free(match->path);
        tkui_free(match);
    }
}

/**
 * @brief Creates an empty owner collection of names with a shared allocator.
 * @param result Required output; NULL on error.
 * @return OK or ARGUMENT/MEMORY; directory or display not required.
 */
tkui_status tkui_font_family_list_create(tkui_font_family_list **result)
{
    tkui_font_family_list *families;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = NULL;
    families = (tkui_font_family_list *)tkui_alloc(sizeof(*families));
    if (!families)
    {
        return TKUI_ERROR_MEMORY;
    }
    families->names = NULL;
    families->count = families->capacity = 0;
    *result = families;
    return TKUI_OK;
}

/**
 * @brief Adds a name copy with binary lookup and geometric backup up to 4096 records.
 * @param families A custom valid list, not NULL.
 * @param name Borrowing name UTF-8 with zero up to 256 bytes, not NULL.
 * @return OK or ARGUMENT/FORMAT/MEMORY/UNSUPPORTED; failure does not change names, count and capacity.
 */
tkui_status tkui_font_family_list_add(tkui_font_family_list *families, const char *name)
{
    size_t bytes = 0, low = 0, high, index, capacity;
    char *copy;
    char **names;
    if (!families || !name)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    while (bytes <= 256 && name[bytes])
    {
        ++bytes;
    }
    if (!bytes || bytes > 256 || !tkui_utf8_validate(name))
    {
        return TKUI_ERROR_FORMAT;
    }
    high = families->count;
    while (low < high)
    {
        size_t middle = low + (high - low) / 2;
        int order = strcmp(families->names[middle], name);
        if (!order)
        {
            return TKUI_OK;
        }
        if (order < 0)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }
    if (families->count == 4096)
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    copy = (char *)tkui_alloc(bytes + 1);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    memcpy(copy, name, bytes + 1);
    names = families->names;
    capacity = families->capacity;
    if (families->count == capacity)
    {
        capacity = capacity ? capacity * 2 : 16;
        names = (char **)tkui_alloc(capacity * sizeof(*names));
        if (!names)
        {
            tkui_free(copy);
            return TKUI_ERROR_MEMORY;
        }
        /* The old array is released only after all selections for successful insertion. */
        for (index = 0; index < low; ++index)
        {
            names[index] = families->names[index];
        }
        for (index = low; index < families->count; ++index)
        {
            names[index + 1] = families->names[index];
        }
        tkui_free(families->names);
    }
    else
    {
        memmove(names + low + 1, names + low, (families->count - low) * sizeof(*names));
    }
    names[low] = copy;
    families->names = names;
    families->capacity = capacity;
    ++families->count;
    return TKUI_OK;
}

/**
 * @brief Releases all custom strings without calling the system provider.
 * @param families The pass list is either NULL; no active readers.
 * @return Returns nothing; directory memory and files are not affected.
 */
void tkui_font_family_list_destroy(tkui_font_family_list *families)
{
    if (families)
    {
        size_t index;
        for (index = 0; index < families->count; ++index)
        {
            tkui_free(families->names[index]);
        }
        tkui_free(families->names);
        tkui_free(families);
    }
}
