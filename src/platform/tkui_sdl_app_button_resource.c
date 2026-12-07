/** @file tkui_sdl_app_button_resource.c @brief Optional PE resource adapter SDL buttons. */
#include "tkui_sdl_app_internal.h"
#include <tactik/tkui_unicode.h>
#if defined(_WIN32) && defined(TACTIK_SDL_APP_TEXT)
#include <tactik/core/tkui_image_decode.h>
#include <limits.h>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

/**
 * @brief Checks for a Unicode resource name or a non-empty numeric Win32 identifier.
 * @param name Borrowing name wchar_t or ID 1..65535; NULL is not allowed.
 * @return 1 for valid name/ID, otherwise 0; no memory is allocated, no locale is used.
 */
static int resource_name_valid(const wchar_t *name)
{
    if (!name)
    {
        return 0;
    }
    if ((uintptr_t)name <= 65535)
    {
        return 1;
    }
    return name[0] && tkui_wide_to_utf8(name, NULL, 0) != 0;
}

/**
 * @brief Loads button/PictureBox resource or ready GifAnimation frames with common decoder.
 * @param widget Borrowed SDL button/PictureBox/GifAnimation UI thread; not NULL.
 * @param module Borrowed HMODULE or NULL for EXE; not renamed on Linux.
 * @param name Non-empty Unicode name wchar_t or ID 1..65535; NULL is not allowed.
 * @param type Unicode name/ID of the type or NULL for RCDATA; RT_BITMAP is converted to BMP.
 * @return OK or error in/IO/FORMAT/MEMORY/layout check; Linux returns UNSUPPORTED.
 * @note Borrowing resource bytes are used until returned; the old image lives on failure.
 */
static tkui_status image_load_resource(tkui_widget *widget,
                                       void *module,
                                       const wchar_t *name,
                                       const wchar_t *type)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status == TKUI_OK && widget->state.kind != TKUI_PICTURE_BOX &&
        widget->state.kind != TKUI_GIF_ANIMATION)
    {
        status = tkui_sdl_app_button_check(widget);
    }
    if (status != TKUI_OK)
    {
        return status;
    }
    if (!resource_name_valid(name) || (type && !resource_name_valid(type)))
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
#if defined(_WIN32) && defined(TACTIK_SDL_APP_TEXT)
    {
        HRSRC resource;
        HGLOBAL loaded;
        DWORD bytes;
        const void *data;
        unsigned char *encoded = NULL;
        size_t encoded_bytes;
        if (!type)
        {
            type = MAKEINTRESOURCEW(10);
        }
        resource = FindResourceW((HMODULE)module, name, type);
        if (!resource)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_IO);
        }
        bytes = SizeofResource((HMODULE)module, resource);
        loaded = LoadResource((HMODULE)module, resource);
        data = loaded ? LockResource(loaded) : NULL;
        if (!data || !bytes)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_IO);
        }
        if (bytes > INT_MAX)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_FORMAT);
        }
        if (widget->state.kind == TKUI_GIF_ANIMATION)
        {
            /* GIF accepts only full encoded bytes as the native resource path. */
            return tkui_gif_animation_load_memory(widget, data, bytes);
        }
        if (IS_INTRESOURCE(type) && (uintptr_t)type == 14)
        {
            return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
        }
        if (IS_INTRESOURCE(type) && (uintptr_t)type == 2)
        {
            status = tkui_image_wrap_dib(data, bytes, &encoded, &encoded_bytes);
            if (status != TKUI_OK)
            {
                return tkui_sdl_app_remember(widget->state.app, status);
            }
            status = widget->state.kind == TKUI_PICTURE_BOX
                         ? tkui_picture_box_load_memory(widget, encoded, encoded_bytes)
                         : tkui_button_load_memory(widget, encoded, encoded_bytes);
            tkui_free(encoded);
            /* load_memory can close the node from the layout callback: widget no longer readable. */
            return status;
        }
        return widget->state.kind == TKUI_PICTURE_BOX
                   ? tkui_picture_box_load_memory(widget, data, bytes)
                   : tkui_button_load_memory(widget, data, bytes);
    }
#else
    (void)module;
    return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_UNSUPPORTED);
#endif
}

/**
 * @brief Loads the button image from the PE resource, saving the previous one in case of error.
 * @param widget Borrowed live component of the current thread button; not NULL.
 * @param module Borrowed HMODULE or NULL for EXE; not renamed on Linux.
 * @param name A non-empty Unicode name or ID 1..65535; not NULL.
 * @param type Borrowing Unicode name/ID of type or NULL for RCDATA.
 * @return OK or error; Linux returns UNSUPPORTED, RT_BITMAP returns common kernel.
 */
tkui_status tkui_button_load_resource(tkui_widget *widget,
                                      void *module,
                                      const wchar_t *name,
                                      const wchar_t *type)
{
    tkui_status status = tkui_sdl_app_button_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    return image_load_resource(widget, module, name, type);
}

/**
 * @brief Loads PictureBox image from PE resource, saving the previous one on error.
 * @param widget Borrowed live PictureBox of the current thread; not NULL.
 * @param module Borrowed HMODULE or NULL for EXE; not renamed on Linux.
 * @param name A non-empty Unicode name or ID 1..65535; not NULL.
 * @param type Borrowing Unicode name/ID of type or NULL for RCDATA.
 * @return OK or error; Linux returns UNSUPPORTED, RT_BITMAP returns common kernel.
 */
tkui_status tkui_picture_box_load_resource(tkui_widget *widget,
                                           void *module,
                                           const wchar_t *name,
                                           const wchar_t *type)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind != TKUI_PICTURE_BOX)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return image_load_resource(widget, module, name, type);
}

/**
 * @brief Loads GIF from PE resource; on Linux explicitly returns UNSUPPORTED.
 * @param widget Borrowed from the live GifAnimation UI thread; not NULL.
 * @param module Borrowing HMODULE or NULL for EXE; not used after return.
 * @param name A non-empty Unicode name or ID 1..65535; not NULL.
 * @param type Borrowing Unicode name/ID of type or NULL for RCDATA.
 * @return OK or check/IO/decoder/layout error; previous model is retained on failure.
 */
tkui_status tkui_gif_animation_load_resource(tkui_widget *widget,
                                             void *module,
                                             const wchar_t *name,
                                             const wchar_t *type)
{
    tkui_status status = tkui_sdl_app_widget_check(widget);
    if (status != TKUI_OK)
    {
        return status;
    }
    if (widget->state.kind != TKUI_GIF_ANIMATION)
    {
        return tkui_sdl_app_remember(widget->state.app, TKUI_ERROR_ARGUMENT);
    }
    return image_load_resource(widget, module, name, type);
}
