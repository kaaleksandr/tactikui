/** @file tkui_font_locator_win.cpp @brief Families and local files through basic DirectWrite. */
#include "tkui_font_locator_internal.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwrite.h>
#include <cstring>
#include <new>

/** @brief Only COM-directory, no renderer/shaper, STL and synthetic drawings. */
struct tkui_font_locator
{
    IDWriteFactory *factory;
    IDWriteFontCollection *fonts;
    HMODULE module;
};

/**
 * @brief Converts a COM failure to an independent state without changing the global COM initialization.
 * @param result HRESULT of the completed call.
 * @return MEMORY for E_OUTOFMEMORY, otherwise PLATFORM.
 */
static tkui_status locator_com_error(HRESULT result)
{
    return result == E_OUTOFMEMORY ? TKUI_ERROR_MEMORY : TKUI_ERROR_PLATFORM;
}

/**
 * @brief Copy a single localized DirectWrite name without dependence on the lifetime of the COM string.
 * @param family Borrowing directory family before return; not nullptr.
 * @param families Provider custom list that can be modified; not nullptr.
 * @return OK or MEMORY/PLATFORM/UNSUPPORTED; names not suitable for request are excluded.
 */
static tkui_status locator_add_family(IDWriteFontFamily *family, tkui_font_family_list *families)
{
    IDWriteLocalizedStrings *names = nullptr;
    UINT32 index = 0, length = 0;
    BOOL found = FALSE;
    wchar_t wide[257];
    char utf8[257];
    HRESULT result = family->GetFamilyNames(&names);
    if (FAILED(result))
    {
        return locator_com_error(result);
    }
    if (!names->GetCount())
    {
        names->Release();
        return TKUI_OK;
    }
    result = names->FindLocaleName(L"en-us", &index, &found);
    if (SUCCEEDED(result))
    {
        if (!found)
        {
            index = 0;
        }
        result = names->GetStringLength(index, &length);
    }
    if (SUCCEEDED(result) && length && length <= 256)
    {
        result = names->GetString(index, wide, 257);
    }
    names->Release();
    if (FAILED(result))
    {
        return locator_com_error(result);
    }
    if (!length || length > 256)
    {
        return TKUI_OK;
    }
    size_t bytes = tkui_wide_to_utf8(wide, utf8, sizeof(utf8));
    if (!bytes || bytes > sizeof(utf8))
    {
        return TKUI_OK;
    }
    tkui_status status = tkui_font_family_list_add(families, utf8);
    return status == TKUI_ERROR_FORMAT ? TKUI_OK : status;
}

/**
 * @brief Lists the basic DirectWrite families in an independent sorted UTF-8 list.
 * @param locator Borrowed live COM directory; not nullptr, no parallel handling.
 * @param result Mandatory possessive output; nullptr on error.
 * @return OK or ARGUMENT/MEMORY/PLATFORM/UNSUPPORTED; window, raster and cloud download not needed.
 */
tkui_status tkui_font_locator_list_families(tkui_font_locator *locator,
                                            tkui_font_family_list **result)
{
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = nullptr;
    if (!locator)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    UINT32 count = locator->fonts->GetFontFamilyCount();
    if (count > 4096)
    {
        return TKUI_ERROR_UNSUPPORTED;
    }
    tkui_font_family_list *families = nullptr;
    tkui_status status = tkui_font_family_list_create(&families);
    for (UINT32 index = 0; index < count && status == TKUI_OK; ++index)
    {
        IDWriteFontFamily *family = nullptr;
        HRESULT obtained = locator->fonts->GetFontFamily(index, &family);
        if (FAILED(obtained))
        {
            status = locator_com_error(obtained);
        }
        else
        {
            status = locator_add_family(family, families);
            family->Release();
        }
    }
    if (status == TKUI_OK)
    {
        *result = families;
    }
    else
    {
        tkui_font_family_list_destroy(families);
    }
    return status;
}

/**
 * @brief Creates the DirectWrite base directory available in Windows 7 without initializing the window.
 * @param result Mandatory possessive output; nullptr on failure.
 * @param check_for_updates TRUE checks font installation immediately; FALSE uses cache.
 * @return OK or ARGUMENT/MEMORY/PLATFORM; CoInitialize/CoUninitialize are not called.
 */
static tkui_status locator_create(tkui_font_locator **result, BOOL check_for_updates)
{
    tkui_font_locator *locator;
    IUnknown *factory_object = nullptr;
    HRESULT status;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = nullptr;
    void *memory = tkui_alloc(sizeof(*locator));
    if (!memory)
    {
        return TKUI_ERROR_MEMORY;
    }
    locator = new (memory) tkui_font_locator();
    WCHAR directory[MAX_PATH];
    const WCHAR suffix[] = L"\\dwrite.dll";
    UINT length = GetSystemDirectoryW(directory, MAX_PATH);
    if (!length || length > MAX_PATH - sizeof(suffix) / sizeof(*suffix))
    {
        tkui_font_locator_destroy(locator);
        return TKUI_ERROR_PLATFORM;
    }
    std::memcpy(directory + length, suffix, sizeof(suffix));
    /* The system absolute path excludes searching for DLLs near the application; explicit files do not require it. */
    locator->module = LoadLibraryW(directory);
    if (!locator->module)
    {
        tkui_font_locator_destroy(locator);
        return TKUI_ERROR_PLATFORM;
    }
    FARPROC address = GetProcAddress(locator->module, "DWriteCreateFactory");
    decltype(&DWriteCreateFactory) create_factory = nullptr;
    static_assert(sizeof(create_factory) == sizeof(address), "Windows function pointer ABI");
    std::memcpy(&create_factory, &address, sizeof(create_factory));
    if (!create_factory)
    {
        tkui_font_locator_destroy(locator);
        return TKUI_ERROR_PLATFORM;
    }
    status = create_factory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), &factory_object);
    locator->factory = static_cast<IDWriteFactory *>(factory_object);
    if (SUCCEEDED(status))
    {
        /* Components use the system cache; the explicit directory requests an immediate update. */
        status = locator->factory->GetSystemFontCollection(&locator->fonts, check_for_updates);
    }
    if (FAILED(status))
    {
        tkui_font_locator_destroy(locator);
        return locator_com_error(status);
    }
    *result = locator;
    return TKUI_OK;
}

/**
 * @brief Creates an independent directory link with immediate check of installed fonts.
 * @param result Mandatory possessive output; nullptr on failure.
 * @return OK or ARGUMENT/MEMORY/PLATFORM; the global COM state is not changed.
 */
tkui_status tkui_font_locator_create(tkui_font_locator **result)
{
    return locator_create(result, TRUE);
}

/**
 * @brief Creates a directory for text, avoiding re-sync checks for font installation.
 * @param result Mandatory possessive output; nullptr on failure.
 * @return OK or ARGUMENT/MEMORY/PLATFORM; COM references belong to the new directory.
 */
tkui_status tkui_font_locator_create_for_text(tkui_font_locator **result)
{
    return locator_create(result, FALSE);
}

/**
 * @brief Releases its own COM links without closing another's shared factory.
 * @param locator The context to be passed is either nullptr, with no active match.
 * @return Returns nothing; the returned paths/font/layout are directory independent.
 */
void tkui_font_locator_destroy(tkui_font_locator *locator)
{
    if (locator)
    {
        if (locator->fonts)
        {
            locator->fonts->Release();
        }
        if (locator->factory)
        {
            locator->factory->Release();
        }
        if (locator->module)
        {
            FreeLibrary(locator->module);
        }
        tkui_free(locator);
    }
}

/**
 * @brief Gets the local UTF-8 path of one real file and face index.
 * @param font Borrowed DWrite font before return; not nullptr.
 * @param result Mandatory possessive output; nullptr on error.
 * @return OK or MEMORY/PLATFORM/FORMAT/UNSUPPORTED; cloud/multifile faces are not loaded.
 */
static tkui_status locator_file(IDWriteFont *font, tkui_font_match **result)
{
    IDWriteFontFace *face = nullptr;
    IDWriteFontFile *file = nullptr;
    IDWriteFontFileLoader *loader = nullptr;
    IDWriteLocalFontFileLoader *local = nullptr;
    const void *key = nullptr;
    void *local_object = nullptr;
    WCHAR *wide = nullptr;
    uint16_t *units = nullptr;
    char *utf8 = nullptr;
    UINT32 count = 0, key_bytes = 0, length = 0;
    size_t bytes;
    HRESULT status;
    tkui_status outcome = TKUI_ERROR_UNSUPPORTED;
    *result = nullptr;
    if (font->GetSimulations() != DWRITE_FONT_SIMULATIONS_NONE)
    {
        return outcome;
    }
    status = font->CreateFontFace(&face);
    if (FAILED(status))
    {
        return locator_com_error(status);
    }
    status = face->GetFiles(&count, nullptr);
    if (FAILED(status) || count != 1 || face->GetIndex() > 65535)
    {
        goto cleanup;
    }
    status = face->GetFiles(&count, &file);
    if (FAILED(status))
    {
        goto cleanup;
    }
    status = file->GetReferenceKey(&key, &key_bytes);
    if (FAILED(status))
    {
        goto cleanup;
    }
    status = file->GetLoader(&loader);
    if (FAILED(status))
    {
        goto cleanup;
    }
    status = loader->QueryInterface(__uuidof(IDWriteLocalFontFileLoader), &local_object);
    local = static_cast<IDWriteLocalFontFileLoader *>(local_object);
    if (FAILED(status))
    {
        goto cleanup;
    }
    status = local->GetFilePathLengthFromKey(key, key_bytes, &length);
    if (FAILED(status) || !length || length > 32767)
    {
        goto cleanup;
    }
    wide = static_cast<WCHAR *>(tkui_alloc((static_cast<size_t>(length) + 1) * sizeof(*wide)));
    if (!wide)
    {
        outcome = TKUI_ERROR_MEMORY;
        goto cleanup;
    }
    status = local->GetFilePathFromKey(key, key_bytes, wide, length + 1);
    if (FAILED(status))
    {
        goto cleanup;
    }
    units = static_cast<uint16_t *>(tkui_alloc((static_cast<size_t>(length) + 1) * sizeof(*units)));
    if (!units)
    {
        outcome = TKUI_ERROR_MEMORY;
        goto cleanup;
    }
    /* WCHAR and uint16_t have different C++ types: copy the units without violating strict aliasing. */
    for (UINT32 index = 0; index <= length; ++index)
    {
        units[index] = static_cast<uint16_t>(wide[index]);
    }
    bytes = tkui_utf16_to_utf8(units, nullptr, 0);
    if (!bytes || bytes > 131073)
    {
        outcome = TKUI_ERROR_FORMAT;
        goto cleanup;
    }
    utf8 = static_cast<char *>(tkui_alloc(bytes));
    if (!utf8)
    {
        outcome = TKUI_ERROR_MEMORY;
        goto cleanup;
    }
    if (tkui_utf16_to_utf8(units, utf8, bytes) != bytes)
    {
        outcome = TKUI_ERROR_FORMAT;
        goto cleanup;
    }
    outcome = tkui_font_match_copy(utf8, static_cast<int>(face->GetIndex()), result);
cleanup:
    if (status == E_OUTOFMEMORY)
    {
        outcome = TKUI_ERROR_MEMORY;
    }
    tkui_free(utf8);
    tkui_free(units);
    tkui_free(wide);
    if (local)
    {
        local->Release();
    }
    if (loader)
    {
        loader->Release();
    }
    if (file)
    {
        file->Release();
    }
    face->Release();
    return outcome;
}

/**
 * @brief Checks the real faces of one family in order of proximity of drawing.
 * @param locator Borrowed directory; not nullptr.
 * @param family_index The current index of the directory family.
 * @param request Borrowing verified request before returning; not nullptr.
 * @param result Mandatory possessive output; nullptr on error.
 * @return OK or MEMORY/PLATFORM/UNSUPPORTED; maximum 64 people per family.
 */
static tkui_status locator_family(tkui_font_locator *locator,
                                  UINT32 family_index,
                                  const tkui_font_request *request,
                                  tkui_font_match **result)
{
    IDWriteFontFamily *family = nullptr;
    IDWriteFontList *list = nullptr;
    int weight = request->weight ? request->weight : 400;
    HRESULT status = locator->fonts->GetFontFamily(family_index, &family);
    tkui_status outcome = TKUI_ERROR_UNSUPPORTED;
    if (FAILED(status))
    {
        return locator_com_error(status);
    }
    /* DirectWrite allows all weights 1..999, including unnamed enum values:
       https://learn.microsoft.com/windows/win32/api/dwrite/ne-dwrite-dwrite_font_weight */
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    status = family->GetMatchingFonts(static_cast<DWRITE_FONT_WEIGHT>(weight > 999 ? 999 : weight),
                                      DWRITE_FONT_STRETCH_NORMAL,
                                      request->italic ? DWRITE_FONT_STYLE_ITALIC
                                                      : DWRITE_FONT_STYLE_NORMAL,
                                      &list);
    family->Release();
    if (FAILED(status))
    {
        return locator_com_error(status);
    }
    for (UINT32 index = 0; index < list->GetFontCount() && index < 64; ++index)
    {
        IDWriteFont *font = nullptr;
        bool complete = true;
        status = list->GetFont(index, &font);
        if (FAILED(status))
        {
            outcome = locator_com_error(status);
            break;
        }
        for (size_t point = 0; point < request->count; ++point)
        {
            BOOL present = FALSE;
            if (tkui_unicode_is_default_ignorable(request->codepoints[point]))
            {
                continue;
            }
            status = font->HasCharacter(request->codepoints[point], &present);
            if (FAILED(status) || !present)
            {
                if (FAILED(status))
                {
                    outcome = locator_com_error(status);
                }
                complete = false;
                break;
            }
        }
        if (complete)
        {
            outcome = locator_file(font, result);
        }
        font->Release();
        if (outcome != TKUI_ERROR_UNSUPPORTED)
        {
            break;
        }
    }
    list->Release();
    return outcome;
}

/**
 * @brief First selects the preferred family, then the local system fallback by coverage.
 * @param locator Borrowing context before return; not nullptr.
 * @param request Borrowing checked request before returning; not nullptr.
 * @param result Mandatory possessive output; nullptr on failure.
 * @return OK or ARGUMENT/MEMORY/PLATFORM/FORMAT/UNSUPPORTED; maximum 4096 families.
 */
tkui_status tkui_font_locator_match(tkui_font_locator *locator,
                                    const tkui_font_request *request,
                                    tkui_font_match **result)
{
    WCHAR family[257];
    uint16_t units[257];
    size_t length;
    const char *name;
    UINT32 preferred = UINT32_MAX;
    BOOL exists = FALSE;
    HRESULT status;
    tkui_status outcome = TKUI_ERROR_UNSUPPORTED;
    if (!result)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    *result = nullptr;
    if (!locator || !tkui_font_request_valid(request))
    {
        return TKUI_ERROR_ARGUMENT;
    }
    name = request->family && *request->family ? request->family : "system-ui";
    if (std::strcmp(name, "system-ui") == 0 || std::strcmp(name, "sans-serif") == 0)
    {
        name = "Segoe UI";
    }
    else if (std::strcmp(name, "serif") == 0)
    {
        name = "Times New Roman";
    }
    else if (std::strcmp(name, "monospace") == 0)
    {
        name = "Consolas";
    }
    length = tkui_utf8_to_utf16(name, units, 257);
    if (!length)
    {
        return TKUI_ERROR_ARGUMENT;
    }
    for (size_t index = 0; index < length; ++index)
    {
        family[index] = static_cast<WCHAR>(units[index]);
    }
    status = locator->fonts->FindFamilyName(family, &preferred, &exists);
    if (FAILED(status))
    {
        return locator_com_error(status);
    }
    if (!exists)
    {
        status = locator->fonts->FindFamilyName(L"Segoe UI", &preferred, &exists);
        if (FAILED(status))
        {
            return locator_com_error(status);
        }
    }
    if (exists)
    {
        outcome = locator_family(locator, preferred, request, result);
        if (outcome != TKUI_ERROR_UNSUPPORTED)
        {
            return outcome;
        }
    }
    for (UINT32 index = 0; index < locator->fonts->GetFontFamilyCount() && index < 4096; ++index)
    {
        if (exists && index == preferred)
        {
            continue;
        }
        outcome = locator_family(locator, index, request, result);
        if (outcome != TKUI_ERROR_UNSUPPORTED)
        {
            return outcome;
        }
    }
    return outcome;
}
