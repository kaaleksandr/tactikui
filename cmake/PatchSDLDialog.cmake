## @file PatchSDLDialog.cmake
## @brief Initialize OLE on SDL Windows dialog worker threads before calling Shell dialogs.

## @brief Initializes COM and OLE for the native dialog calls in the pinned SDL archive.
## @param source Absolute source directory of the unpacked SDL checkout; not NULL.
## @return Returns nothing; an unexpected source revision stops configuration.
function(tactik_patch_sdl_dialog source)
    file(LOCK "${source}/.tactik-dialog-patch.lock" GUARD FUNCTION TIMEOUT 30)
    set(path "${source}/src/dialog/windows/SDL_windowsdialog.c")
    file(READ "${path}" contents)
    if(contents MATCHES "Tactik UI: initialize OLE for native dialog thread")
        return()
    endif()

    set(include_before [=[#include <shlobj.h>]=])
    string(FIND "${contents}" "${include_before}" include_position)
    if(include_position LESS 0)
        message(FATAL_ERROR "Pinned SDL Windows dialog source differs from the expected revision")
    endif()
    set(include_after [=[#include <shlobj.h>
#include <ole2.h>]=])
    string(REPLACE "${include_before}" "${include_after}" contents "${contents}")

    set(file_call [=[    BOOL result = pGetAnyFileName(&dialog);]=])
    string(FIND "${contents}" "${file_call}" file_position)
    if(file_position LESS 0)
        message(FATAL_ERROR "Pinned SDL file dialog call differs from the expected revision")
    endif()
    set(file_call_with_ole [=[    /* Tactik UI: initialize OLE for native dialog thread. */
    HRESULT ole_status = OleInitialize(NULL);
    if (FAILED(ole_status))
    {
        SDL_SetError(
            "OleInitialize failed for Windows file dialog: 0x%.8x", (unsigned int)ole_status);
        SDL_free(title_w);
        SDL_free(filebuffer);
        callback(userdata, NULL, -1);
        return;
    }
    BOOL result = pGetAnyFileName(&dialog);
    OleUninitialize();]=])
    string(REPLACE "${file_call}" "${file_call_with_ole}" contents "${contents}")

    set(folder_call [=[    LPITEMIDLIST lpItem = SHBrowseForFolderW(&dialog);]=])
    string(FIND "${contents}" "${folder_call}" folder_position)
    if(folder_position LESS 0)
        message(FATAL_ERROR "Pinned SDL folder dialog call differs from the expected revision")
    endif()
    set(folder_call_with_ole [=[    /* Tactik UI: initialize OLE for native dialog thread. */
    HRESULT ole_status = OleInitialize(NULL);
    if (FAILED(ole_status))
    {
        SDL_SetError(
            "OleInitialize failed for Windows folder dialog: 0x%.8x", (unsigned int)ole_status);
        SDL_free(title_w);
        callback(userdata, NULL, -1);
        return;
    }
    LPITEMIDLIST lpItem = SHBrowseForFolderW(&dialog);
    OleUninitialize();]=])
    string(REPLACE "${folder_call}" "${folder_call_with_ole}" contents "${contents}")

    file(WRITE "${path}" "${contents}")
endfunction()
