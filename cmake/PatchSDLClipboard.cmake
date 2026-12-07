## @file PatchSDLClipboard.cmake
## @brief Point backport upstream clipboard protection when creating Windows popup SDL 3.2.30.

## @brief Corrects only the known source of the fixed archive, re-calling is safe.
## @param source Catalogue of unpacked SDL; Mandatory, possession does not change.
## @return Nothing returns; unknown source causes an error before writing the file.
function(tactik_patch_sdl_clipboard source)
    file(LOCK "${source}/.tactik-clipboard-patch.lock" GUARD FUNCTION TIMEOUT 30)
    set(path "${source}/src/video/windows/SDL_windowsclipboard.c")
    file(READ "${path}" contents)
    if(contents MATCHES "Tactik UI: clipboard window lifecycle backport")
        return()
    endif()
    set(previous [=[static BOOL WIN_OpenClipboard(SDL_VideoDevice *_this)
{
    // Retry to open the clipboard in case another application has it open
    const int MAX_ATTEMPTS = 3;
    int attempt;
    HWND hwnd = NULL;

    if (_this->windows) {
        hwnd = _this->windows->internal->hwnd;
    }
    for (attempt = 0; attempt < MAX_ATTEMPTS; ++attempt) {
        if (OpenClipboard(hwnd)) {
            return TRUE;
        }
        SDL_Delay(10);
    }]=])
    string(APPEND previous "\n    return FALSE;\n}")
    string(FIND "${contents}" "${previous}" found)
    if(found LESS 0)
        message(FATAL_ERROR "Pinned SDL clipboard source differs from the expected 3.2.30 code")
    endif()
    # When creating a popup list SDL It already contains a new entry with internal=NULL.
    # Upstream selects the first truly initialized window, saving HWND=NULL fallback.
    set(replacement [=[/**
 * @brief Opens clipboard, skipping windows with unfinished life.
 * @param _this Borrowed live video device UI-stream NULL.
 * @return TRUE If successful, caller closes the clipboard. FALSE after three failed attempts.
 * @note Tactik UI: clipboard window lifecycle backport; logic of fixing upstream SDL.
 */
static BOOL WIN_OpenClipboard(SDL_VideoDevice *_this)
{
    const int MAX_ATTEMPTS = 3;
    int attempt;
    HWND hwnd = NULL;
    SDL_Window *candidate = _this->windows;

    /* The new record is already on the list, but its native data may not be available yet. */
    while (candidate)
    {
        if (candidate->internal)
        {
            hwnd = candidate->internal->hwnd;
            break;
        }
        candidate = candidate->next;
    }
    for (attempt = 0; attempt < MAX_ATTEMPTS; ++attempt)
    {
        if (OpenClipboard(hwnd))
        {
            return TRUE;
        }
        SDL_Delay(10);
    }
    return FALSE;
}]=])
    string(REPLACE "${previous}" "${replacement}" contents "${contents}")
    file(WRITE "${path}" "${contents}")
endfunction()
