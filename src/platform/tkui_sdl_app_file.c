/** @file tkui_sdl_app_file.c @brief Synchronous file API over asynchronous SDL callback. */
#include "tkui_sdl_app_internal.h"
#include "../core/tkui_file_selection.h"
#include "../core/tkui_file_filter.h"
#include <tactik/tkui_unicode.h>
#include <SDL3/SDL.h>
#include <stdint.h>
#include <string.h>

#ifdef TACTIK_TESTING
/** @brief Replace the SDK in the test library; NULL activates the current dialog. */
void(SDLCALL *tkui_sdl_app_test_file_dialog)(SDL_FileDialogType,
                                             SDL_DialogFileCallback,
                                             void *,
                                             SDL_PropertiesID);
#endif

/** @brief Callback uses only SDL memory; the shared allocator remains in the UI thread. */
typedef struct file_reply
{
    SDL_AtomicInt ready;
    char **paths;
    size_t count;
    int filter;
    tkui_status status;
} file_reply;

/**
 * @brief Copy the temporary SDK response without referring to the application or its allocator.
 * @param context Borrowed file_reply before ready; not NULL.
 * @param paths Borrowed SDK null-terminated array; NULL means error.
 * @param filter The selected null index or -1 if the SDK does not report the filter.
 * @return Returns nothing; the signal publishes a full copy for the UI thread.
 */
static void SDLCALL file_receive(void *context, const char *const *paths, int filter)
{
    file_reply *reply = (file_reply *)context;
    size_t index;
    reply->status = paths ? TKUI_OK : TKUI_ERROR_PLATFORM;
    reply->filter = filter;
    if (paths)
    {
        while (paths[reply->count])
        {
            ++reply->count;
        }
        if (reply->count > SIZE_MAX / sizeof(*reply->paths))
        {
            reply->status = TKUI_ERROR_MEMORY;
        }
        else if (reply->count)
        {
            reply->paths = (char **)SDL_calloc(reply->count, sizeof(*reply->paths));
            if (!reply->paths)
            {
                reply->status = TKUI_ERROR_MEMORY;
            }
            else
            {
                for (index = 0; index < reply->count; ++index)
                {
                    reply->paths[index] = SDL_strdup(paths[index]);
                    if (!reply->paths[index])
                    {
                        reply->status = TKUI_ERROR_MEMORY;
                        break;
                    }
                }
            }
        }
    }
    /* The last callback to the session; after the UI signal can release the response. */
    SDL_SetAtomicInt(&reply->ready, 1);
}

/**
 * @brief Checks the application, owner and all encoding settings up to allocations/SDK.
 * @param app Borrowed UI thread application; not NULL.
 * @param owner Live available app window outside of update package or NULL.
 * @param options Borrowing settings; not NULL, strings with zeros or NULL for defaults.
 * @param selection Mandatory exit of possession, only the pointer is checked.
 * @return OK, ARGUMENT/THREAD or UNSUPPORTED for configurations without SDL equivalent.
 */
static tkui_status file_check(tkui_app *app,
                              tkui_window *owner,
                              const tkui_file_dialog_options_utf8 *options,
                              const void *selection)
{
    const char *strings[5];
    size_t index;
    tkui_status status = tkui_sdl_app_check(app);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (app->state.quit_requested || !options || !selection ||
        (owner &&
         (tkui_sdl_app_widget_check(owner) != TKUI_OK || owner->state.app != app ||
          owner->state.kind != TKUI_WINDOW || !owner->state.enabled || owner->state.update_depth)))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    if (options->mode < TKUI_FILE_DIALOG_OPEN || options->mode > TKUI_FILE_DIALOG_FOLDER ||
        options->filter_count > 128 ||
        (options->flags & ~(unsigned)(TKUI_FILE_DIALOG_MULTI_SELECT | TKUI_FILE_DIALOG_SHOW_HIDDEN |
                                      TKUI_FILE_DIALOG_NO_DEREFERENCE_LINKS)) ||
        (options->filter_count && (!options->filters || options->mode == TKUI_FILE_DIALOG_FOLDER ||
                                   options->filter_index >= options->filter_count)) ||
        (!options->filter_count && options->filter_index) ||
        ((options->flags & TKUI_FILE_DIALOG_MULTI_SELECT) &&
         options->mode != TKUI_FILE_DIALOG_OPEN))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    strings[0] = options->title;
    strings[1] = options->initial_directory;
    strings[2] = options->initial_file_name;
    strings[3] = options->default_extension;
    strings[4] = options->accept_label;
    for (index = 0; index < 5; ++index)
    {
        if (strings[index] && !tkui_utf8_validate(strings[index]))
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    for (index = 0; index < options->filter_count; ++index)
    {
        if (!tkui_utf8_validate(options->filters[index].name) || !options->filters[index].name[0] ||
            !tkui_utf8_validate(options->filters[index].pattern) ||
            !options->filters[index].pattern[0])
        {
            return TKUI_ERROR_ARGUMENT;
        }
    }
    /* SDL does not provide these settings: ignoring them would alter the public contract. */
    if (options->filter_index || (options->default_extension && options->default_extension[0]) ||
        (options->flags & ~(unsigned)TKUI_FILE_DIALOG_MULTI_SELECT))
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    return TKUI_OK;
}

/**
 * @brief Specifies whether the home path is used without the folder prefix.
 * @param name Borrowed non-empty UTF-8 string with zero; not NULL.
 * @return A non-zero value for the path from the root, and in Windows also UNC or the path with the disk.
 */
static int file_name_is_rooted(const char *name)
{
#ifdef _WIN32
    return name[0] == '/' || name[0] == '\\' || name[1] == ':';
#else
    return name[0] == '/';
#endif
}

/**
 * @brief Selects files/folders via SDL, holding filters until the SDK callback is complete.
 * @param app Borrowed UI thread application; not NULL.
 * @param owner A live available app window outside the update package or NULL; ownership is not transferred.
 * @param options Borrowing UTF-8 settings before returning; not NULL.
 * @param selection Null or previous possessive result; not NULL, error/cancel saved.
 * @return OK, CANCEL or NONE with error in the app. Unsupported settings give UNSUPPORTED.
 * @note Waiting handles frames and new inputs from other windows; previous events and QUIT are
 *     deferred. Owner input during display is excluded; other owner events are deferred until
 *     response. SDL does not guarantee support for title/accept/location and modalities on
 *     every desktop.
 */
tkui_dialog_result tkui_file_dialog_show_utf8(tkui_app *app,
                                              tkui_window *owner,
                                              const tkui_file_dialog_options_utf8 *options,
                                              tkui_file_selection_utf8 *selection)
{
    SDL_DialogFileFilter filters[128] = { { NULL, NULL } };
    SDL_PropertiesID properties = 0;
    file_reply reply = { 0 };
    tkui_file_selection wide = { 0 };
    tkui_file_selection_utf8 prepared = { 0 };
    tkui_sdl_app_sdk_guard guard;
    tkui_status status = file_check(app, owner, options, selection);
    tkui_dialog_result result = TKUI_DIALOG_NONE;
    char *location = NULL;
    void *native = NULL;
    size_t index;
    int modal = 0;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return result;
    }
    for (index = 0; index < options->filter_count; ++index)
    {
        char *pattern = NULL;
        status = tkui_file_filter_extensions(options->filters[index].pattern, &pattern);
        if (status != TKUI_OK)
        {
            goto cleanup;
        }
        filters[index].name = options->filters[index].name;
        filters[index].pattern = pattern;
    }
    if (options->initial_directory && options->initial_directory[0])
    {
        SDL_PathInfo info;
        if (!SDL_GetPathInfo(options->initial_directory, &info) ||
            info.type != SDL_PATHTYPE_DIRECTORY)
        {
            status = TKUI_ERROR_IO;
            goto cleanup;
        }
    }
    if (options->initial_directory && options->initial_directory[0] &&
        (!options->initial_file_name || !options->initial_file_name[0] ||
         !file_name_is_rooted(options->initial_file_name)))
    {
        size_t directory = strlen(options->initial_directory);
        const char *file_name = options->initial_file_name ? options->initial_file_name : "";
        size_t name = strlen(file_name);
        if (directory > SIZE_MAX - name - 2)
        {
            status = TKUI_ERROR_MEMORY;
            goto cleanup;
        }
        location = (char *)tkui_alloc(directory + name + 2);
        if (!location)
        {
            status = TKUI_ERROR_MEMORY;
            goto cleanup;
        }
        memcpy(location, options->initial_directory, directory);
        location[directory] = '/';
        /* The closing / allows SDL to distinguish the folder from the initial filename. */
        memcpy(location + directory + 1, file_name, name + 1);
    }
    status = tkui_sdl_app_dialog_prepare(owner);
    if (status != TKUI_OK)
    {
        goto cleanup;
    }
    status = tkui_sdl_app_dialog_begin(app);
    if (status != TKUI_OK)
    {
        goto cleanup;
    }
    modal = 1;
    guard = tkui_sdl_app_sdk_enter(app);
    if (owner && tkui_sdl_window_native_handle(owner->native, &native) != TKUI_SDL_OK)
    {
        status = TKUI_ERROR_PLATFORM;
    }
    properties = SDL_CreateProperties();
    if (!properties ||
        !SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, native) ||
        !SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, filters) ||
        !SDL_SetNumberProperty(
            properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, (Sint64)options->filter_count) ||
        !SDL_SetBooleanProperty(properties,
                                SDL_PROP_FILE_DIALOG_MANY_BOOLEAN,
                                !!(options->flags & TKUI_FILE_DIALOG_MULTI_SELECT)) ||
        (options->title &&
         !SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, options->title)) ||
        (options->accept_label && !SDL_SetStringProperty(properties,
                                                         SDL_PROP_FILE_DIALOG_ACCEPT_STRING,
                                                         options->accept_label)))
    {
        status = TKUI_ERROR_PLATFORM;
    }
    if (status == TKUI_OK)
    {
        const char *initial = location ? location
                              : options->initial_file_name && options->initial_file_name[0]
                                  ? options->initial_file_name
                              : options->initial_directory && options->initial_directory[0]
                                  ? options->initial_directory
                                  : NULL;
        if (initial &&
            !SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, initial))
        {
            status = TKUI_ERROR_PLATFORM;
        }
    }
    if (status == TKUI_OK)
    {
        tkui_status wait_status = TKUI_OK;
        uint64_t started = SDL_GetTicksNS();
        SDL_FileDialogType type = options->mode == TKUI_FILE_DIALOG_SAVE ? SDL_FILEDIALOG_SAVEFILE
                                  : options->mode == TKUI_FILE_DIALOG_FOLDER
                                      ? SDL_FILEDIALOG_OPENFOLDER
                                      : SDL_FILEDIALOG_OPENFILE;
#ifdef TACTIK_TESTING
        if (tkui_sdl_app_test_file_dialog)
        {
            tkui_sdl_app_test_file_dialog(type, file_receive, &reply, properties);
        }
        else
#endif
        {
            SDL_ShowFileDialogWithProperties(type, file_receive, &reply, properties);
        }
        /* Even after a runner error, you cannot release the response until the SDK callback is complete. */
        while (!SDL_GetAtomicInt(&reply.ready))
        {
            unsigned delay = 16;
            if (native)
            {
                tkui_sdl_app_dialog_discard_input(native, started);
            }
            else
            {
                SDL_PumpEvents();
            }
            if (wait_status == TKUI_OK)
            {
                wait_status = tkui_sdl_app_dialog_step(app, owner, started, &delay);
            }
            if (!SDL_GetAtomicInt(&reply.ready) && delay)
            {
                SDL_Delay(delay);
            }
        }
        tkui_sdl_app_dialog_discard_input(native, started);
        status = wait_status == TKUI_OK ? reply.status : wait_status;
    }
    SDL_DestroyProperties(properties);
    tkui_sdl_app_sdk_leave(app, guard);
    if (status == TKUI_OK)
    {
        if (reply.filter < -1 ||
            (reply.filter >= 0 && (size_t)reply.filter >= options->filter_count) ||
            (reply.count > 1 && !(options->flags & TKUI_FILE_DIALOG_MULTI_SELECT)))
        {
            status = TKUI_ERROR_PLATFORM;
        }
        else if (!reply.count || (owner && owner->state.dead) || app->state.quit_requested)
        {
            result = TKUI_DIALOG_CANCEL;
        }
        else
        {
            tkui_file_selection_utf8 borrowed = { reply.paths,
                                                  reply.count,
                                                  reply.filter < 0 ? 0 : (unsigned)reply.filter };
            for (index = 0; index < reply.count; ++index)
            {
                if (!reply.paths[index][0] || !tkui_utf8_validate(reply.paths[index]))
                {
                    status = TKUI_ERROR_PLATFORM;
                    break;
                }
            }
            if (status == TKUI_OK)
            {
                status = tkui_file_selection_to_wide(&borrowed, &wide);
            }
            if (status == TKUI_OK)
            {
                status = tkui_file_selection_to_utf8(&wide, &prepared);
            }
            if (status == TKUI_OK)
            {
                result = TKUI_DIALOG_OK;
            }
        }
    }
cleanup:
    tkui_file_selection_clear(&wide);
    if (reply.paths)
    {
        for (index = 0; index < reply.count; ++index)
        {
            SDL_free(reply.paths[index]);
        }
        SDL_free(reply.paths);
    }
    for (index = 0; index < options->filter_count; ++index)
    {
        tkui_free((void *)filters[index].pattern);
    }
    tkui_free(location);
    if (modal)
    {
        status = tkui_sdl_app_dialog_end(app, status);
        if (status != TKUI_OK)
        {
            result = TKUI_DIALOG_NONE;
        }
    }
    if (status == TKUI_OK && result == TKUI_DIALOG_OK)
    {
        if (owner && owner->state.dead)
        {
            result = TKUI_DIALOG_CANCEL;
        }
        else
        {
            /* Only a successful completion of the collector allows to overwrite the previous result. */
            tkui_file_selection_clear_utf8(selection);
            *selection = prepared;
            memset(&prepared, 0, sizeof(prepared));
        }
    }
    tkui_file_selection_clear_utf8(&prepared);
    tkui_sdl_app_remember(app, status);
    return result;
}

/**
 * @brief Converts the optional classic string to its own UTF-8 buffer.
 * @param text Borrowed wchar_t with zero or NULL; UTF-16 or scalars by sizeof(wchar_t).
 * @param output Mandatory new ownership output for tkui_free; reset before work.
 * @return OK, ARGUMENT if Unicode or MEMORY is incorrect; NULL text is saved.
 */
static tkui_status file_text(const wchar_t *text, const char **output)
{
    size_t count;
    char *copy;
    *output = NULL;
    if (!text)
    {
        return TKUI_OK;
    }
    count = tkui_wide_to_utf8(text, NULL, 0);
    if (!count)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    copy = (char *)tkui_alloc(count);
    if (!copy)
    {
        return TKUI_ERROR_MEMORY;
    }
    tkui_wide_to_utf8(text, copy, count);
    *output = copy;
    return TKUI_OK;
}

/**
 * @brief Adapts classic settings to the single SDL UTF-8 path of file selection.
 * @param app Borrowed UI thread application; not NULL.
 * @param owner Available live app window outside update package or NULL, without transfer of ownership.
 * @param options Required borrowed settings; UTF-16 strings at wchar_t=2, Unicode scalars at
 *     wchar_t=4, NULL string means default.
 * @param selection Null or previously possessed classic result; not NULL.
 * @return OK when selecting, CANCEL when canceling, NONE when saving selection fails. The
 *     limitations of the settings and synchronous waiting match the UTF-8 path.
 */
tkui_dialog_result tkui_file_dialog_show(tkui_app *app,
                                         tkui_window *owner,
                                         const tkui_file_dialog_options *options,
                                         tkui_file_selection *selection)
{
    tkui_file_dialog_options_utf8 utf8 = { 0 };
    tkui_file_dialog_filter_utf8 filters[128] = { { NULL, NULL } };
    tkui_file_selection_utf8 selected = { 0 };
    const wchar_t *strings[5];
    const char **destinations[5];
    tkui_dialog_result result = TKUI_DIALOG_NONE;
    tkui_status status = tkui_sdl_app_check(app);
    size_t index;
    if (status != TKUI_OK)
    {
        tkui_sdl_app_remember(app, status);
        return result;
    }
    if (!options || !selection || options->filter_count > 128 ||
        (options->filter_count && !options->filters))
    {
        tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
        return result;
    }
    strings[0] = options->title;
    strings[1] = options->initial_directory;
    strings[2] = options->initial_file_name;
    strings[3] = options->default_extension;
    strings[4] = options->accept_label;
    destinations[0] = &utf8.title;
    destinations[1] = &utf8.initial_directory;
    destinations[2] = &utf8.initial_file_name;
    destinations[3] = &utf8.default_extension;
    destinations[4] = &utf8.accept_label;
    /* A full classic Unicode check precedes the first self-allocation. */
    for (index = 0; index < 5; ++index)
    {
        if (strings[index] && !tkui_wide_to_utf8(strings[index], NULL, 0))
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            return result;
        }
    }
    for (index = 0; index < options->filter_count; ++index)
    {
        if (!tkui_wide_to_utf8(options->filters[index].name, NULL, 0) ||
            !tkui_wide_to_utf8(options->filters[index].pattern, NULL, 0))
        {
            tkui_sdl_app_remember(app, TKUI_ERROR_ARGUMENT);
            return result;
        }
    }
    utf8.mode = options->mode;
    utf8.flags = options->flags;
    utf8.filter_index = options->filter_index;
    utf8.filter_count = options->filter_count;
    utf8.filters = filters;
    for (index = 0; index < 5 && status == TKUI_OK; ++index)
    {
        status = file_text(strings[index], destinations[index]);
    }
    for (index = 0; index < options->filter_count && status == TKUI_OK; ++index)
    {
        status = file_text(options->filters[index].name, &filters[index].name);
        if (status == TKUI_OK)
        {
            status = file_text(options->filters[index].pattern, &filters[index].pattern);
        }
    }
    if (status == TKUI_OK)
    {
        result = tkui_file_dialog_show_utf8(app, owner, &utf8, &selected);
        status = tkui_app_last_status(app);
        if (result == TKUI_DIALOG_OK)
        {
            status = tkui_file_selection_to_wide(&selected, selection);
            if (status != TKUI_OK)
            {
                result = TKUI_DIALOG_NONE;
            }
        }
    }
    for (index = 0; index < 5; ++index)
    {
        tkui_free((void *)*destinations[index]);
    }
    for (index = 0; index < options->filter_count; ++index)
    {
        tkui_free((void *)filters[index].name);
        tkui_free((void *)filters[index].pattern);
    }
    tkui_file_selection_clear_utf8(&selected);
    tkui_sdl_app_remember(app, status);
    return result;
}
