"""Validate PE headers, section-backed import ranges and Tactik dependency profiles."""

from pathlib import Path
import re
import struct


KNOWN_IMPORTS = {
    # The UI Automation provider uses the Windows 7 system implementation.
    'uiautomationcore.dll': (
        'UiaGetReservedNotSupportedValue',
        'UiaHostProviderFromHwnd',
        'UiaLookupId',
        'UiaRaiseStructureChangedEvent',
        'UiaRaiseAutomationEvent',
        'UiaRaiseAutomationPropertyChangedEvent',
        'UiaReturnRawElementProvider'
    ),
    'bcrypt.dll': ('BCryptGenRandom',),
    'oleaut32.dll': (),
    'ntdll.dll': (
        'NtWriteFile', 'RtlCaptureContext', 'RtlLookupFunctionEntry', 'RtlNtStatusToDosError',
        'RtlPcToFileHeader', 'RtlUnwind', 'RtlUnwindEx', 'RtlVirtualUnwind', 'VerSetConditionMask'
    ),
    # Images are read by Windows 7 tools via COM; ole32 is available from Windows 2000.
    # https://learn.microsoft.com/windows/win32/api/combaseapi/nf-combaseapi-cocreateinstance
    # https://learn.microsoft.com/windows/win32/api/combaseapi/nf-combaseapi-coinitializeex
    # https://learn.microsoft.com/windows/win32/api/combaseapi/nf-combaseapi-couninitialize
    'ole32.dll': (
        'CoCreateInstance',
        # Checks whether the calling stream is in COM mode; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/combaseapi/nf-combaseapi-cogetcontexttoken
        'CoGetContextToken',
        'CoInitializeEx',
        # Paths from the system file selector window are released by COM from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/combaseapi/nf-combaseapi-cotaskmemfree
        'CoTaskMemFree',
        'CoUninitialize',
        # GIF frame information is stored in PROPVARIANT; available until Windows 7.
        # https://learn.microsoft.com/windows/win32/api/propidl/nf-propidl-propvariantclear
        'PropVariantClear'
    ),

    # The examples open the system window of the file selection with UTF-16 text from Windows 2000.
    # https://learn.microsoft.com/windows/win32/api/commdlg/nf-commdlg-getopenfilenamew
    'comdlg32.dll': (
        'GetOpenFileNameW',
        # Color selection and error reading of the system window; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/commdlg/nf-commdlg-choosecolorw
        # https://learn.microsoft.com/windows/win32/api/commdlg/nf-commdlg-commdlgextendederror
        'ChooseColorW',
        'CommDlgExtendedError',
        # System selection of family, size and drawing is available until Windows 7.
        # https://learn.microsoft.com/windows/win32/dlgbox/font-dialog-box
        'ChooseFontW'
    ),

    # SDL connects its HWND handler through the Comctl32 API subclasses 5.8 and later.
    # https://learn.microsoft.com/windows/win32/api/commctrl/nf-commctrl-setwindowsubclass
    'comctl32.dll': (
        'DefSubclassProc',
        'GetWindowSubclass',
        'RemoveWindowSubclass',
        'SetWindowSubclass'
    ),

    # The home folder of the system file selector window; available from Windows Vista.
    # https://learn.microsoft.com/windows/win32/api/shlobj_core/nf-shlobj_core-shcreateitemfromparsingname
    'shell32.dll': ('SHCreateItemFromParsingName',),

    'advapi32.dll': (
        'RegCloseKey',
        'RegCreateKeyExW',
        'RegOpenKeyExW',
        'RegQueryValueExW',
        'RegSetValueExW'
    ),

    'kernel32.dll': (
        'CloseHandle',
        # Search for an item by the beginning of a line or by a complete match; available from Windows Vista.
        # https://learn.microsoft.com/windows/win32/api/stringapiset/nf-stringapiset-comparestringordinal
        'CompareStringOrdinal',
        'CreateEventW',
        'CreateFileW',
        # Checks temporary image files with UTF-16 paths; Windows XP or earlier.
        # https://learn.microsoft.com/windows/win32/api/fileapi/nf-fileapi-createdirectoryw
        'CreateDirectoryW',
        'CreateThread',
        'DeleteFileW',
        'ExitProcess',
        # Read image from program resources; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/libloaderapi/nf-libloaderapi-findresourcew
        'FindResourceW',
        # Local names of the Gregorian calendar; available from Windows Vista.
        # https://learn.microsoft.com/windows/win32/api/winnls/nf-winnls-getcalendarinfoex
        'GetCalendarInfoEx',
        'GetCommandLineW',
        'GetCurrentProcess',
        'GetCurrentThreadId',
        'GetEnvironmentVariableW',
        'GetExitCodeThread',
        # The example checks for the image source file; Windows XP or earlier.
        # https://learn.microsoft.com/windows/win32/api/fileapi/nf-fileapi-getfileattributesw
        'GetFileAttributesW',
        'GetLastError',
        # Start of week and user date format; available from Windows Vista.
        # https://learn.microsoft.com/windows/win32/api/winnls/nf-winnls-getlocaleinfoex
        'GetLocaleInfoEx',
        # Today is defined by local time; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/sysinfoapi/nf-sysinfoapi-getlocaltime
        'GetLocalTime',
        'GetModuleHandleW',
        # Finds the source image next to the example executable.
        # https://learn.microsoft.com/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulefilenamew
        'GetModuleFileNameW',
        'GetProcessHeap',
        'GetStdHandle',
        # https://learn.microsoft.com/windows/win32/api/fileapi/nf-fileapi-gettempfilenamew
        'GetTempFileNameW',
        # GetTempPathW is selected for Windows 7; the new GetTempPath2W is not applied.
        # https://learn.microsoft.com/windows/win32/api/fileapi/nf-fileapi-gettemppathw
        'GetTempPathW',
        'GetTickCount',
        # Localized time format picker; available with Windows Vista.
        # https://learn.microsoft.com/windows/win32/api/datetimeapi/nf-datetimeapi-gettimeformatex
        'GetTimeFormatEx',
        # Access to UTF-16 text in swap memory; Windows XP or earlier.
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-globallock
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-globalsize
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-globalunlock
        'GlobalLock',
        # Text exchange tests use floating memory; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-globalalloc
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-globalfree
        'GlobalAlloc',
        'GlobalFree',
        'GlobalSize',
        'GlobalUnlock',
        'HeapAlloc',
        'HeapFree',
        'HeapReAlloc',
        'HeapValidate',
        # Checks the explicitly specified calendar locale; available from Windows Vista.
        # https://learn.microsoft.com/windows/win32/api/winnls/nf-winnls-isvalidlocalename
        'IsValidLocaleName',
        'lstrlenA',
        # Text comparison of items in choice list checks; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-lstrcmpa
        'lstrcmpA',
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-lstrcmpw
        'lstrcmpW',
        # Compare selected font families case-insensitive; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-lstrcmpiw
        'lstrcmpiW',
        # Compile path to image with length limit; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-lstrcatw
        'lstrcatW',
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-lstrcpyw
        'lstrcpyW',
        # Copy the selected path with a length limit; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-lstrcpynw
        'lstrcpynW',
        # https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-lstrlenw
        'lstrlenW',
        'LoadResource',
        'LockResource',
        'MulDiv',
        'MultiByteToWideChar',
        'OutputDebugStringA',
        'OutputDebugStringW',
        # Measuring drawing time with accurate counter; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/profileapi/nf-profileapi-queryperformancecounter
        # https://learn.microsoft.com/windows/win32/api/profileapi/nf-profileapi-queryperformancefrequency
        'QueryPerformanceCounter',
        'QueryPerformanceFrequency',
        'SizeofResource',
        'ReadFile',
        # https://learn.microsoft.com/windows/win32/api/fileapi/nf-fileapi-removedirectoryw
        'RemoveDirectoryW',
        'SetEvent',
        'SetLastError',
        'Sleep',
        # The state of single-thread application modal windows is stored in TLS; Windows XP and later.
        # https://learn.microsoft.com/windows/win32/api/processthreadsapi/nf-processthreadsapi-tlsalloc
        # https://learn.microsoft.com/windows/win32/api/processthreadsapi/nf-processthreadsapi-tlsfree
        # https://learn.microsoft.com/windows/win32/api/processthreadsapi/nf-processthreadsapi-tlsgetvalue
        # https://learn.microsoft.com/windows/win32/api/processthreadsapi/nf-processthreadsapi-tlssetvalue
        'TlsAlloc',
        'TlsFree',
        'TlsGetValue',
        'TlsSetValue',
        'WaitForSingleObject',
        'WideCharToMultiByte',
        'WriteFile'
    ),

    'user32.dll': (
        'AdjustWindowRectEx',
        # Custom caret of the highlighted caption; features available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-createcaret
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-destroycaret
        'CreateCaret',
        'DestroyCaret',
        # Bundling child windows with a common parent; available since Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-begindeferwindowpos
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-deferwindowpos
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-enddeferwindowpos
        'BeginDeferWindowPos',
        'DeferWindowPos',
        'EndDeferWindowPos',
        'BeginPaint',
        'CallWindowProcW',
        # Centering ContentDialog in the owner client area; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-clienttoscreen
        'ClientToScreen',
        # Read the swap memory contents; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-closeclipboard
        'CloseClipboard',
        # Checks preserve the previous swap contents; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-emptyclipboard
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-enumclipboardformats
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setclipboarddata
        'EmptyClipboard',
        'EnumClipboardFormats',
        'SetClipboardData',
        'CreateWindowExW',
        'DefWindowProcW',
        'DestroyWindow',
        'DispatchMessageW',
        'DrawFocusRect',
        'DrawTextW',
        'EnableWindow',
        # Close the system dialog when an application exits; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-enddialog
        'EndDialog',
        # Testing the buttons and ContentDialog text in actual child windows; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-enumchildwindows
        'EnumChildWindows',
        # Tooltip checks retrieve the flow pop-up windows; available since Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-enumthreadwindows
        'EnumThreadWindows',
        'EndPaint',
        'FillRect',
        'FrameRect',
        # Select the owner of the dialog and restore keyboard input; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getactivewindow
        'GetActiveWindow',
        # Checks the owner and class of the expanded list; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getancestor
        'GetAncestor',
        'GetCapture',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getclassinfoexw
        'GetClassInfoExW',
        # Checking window class when restoring modality; Windows 2000 and later.
        # In x86, GetClassLongPtrW uses GetClassLongW; in x64, GetClassLongPtrW is imported.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getclasslongw
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getclasslongptrw
        'GetClassLongW',
        'GetClassLongPtrW',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getclassnamew
        'GetClassNameW',
        # Checks system dialogs pressing their actual buttons; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getdlgitem
        'GetDlgItem',
        # Testing the effects of system font selection; available from Windows Vista.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-checkdlgbutton
        'CheckDlgButton',
        # Change the size in the system font selector; available until Windows 7.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setdlgitemtextw
        'SetDlgItemTextW',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getclipboarddata
        'GetClipboardData',
        'GetClientRect',
        # Return capture after system scroll; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getcursorpos
        'GetCursorPos',
        'GetDC',
        'GetDlgCtrlID',
        'GetFocus',
        # Verification of the owner of the native caret ComboBox; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getguithreadinfo
        'GetGUIThreadInfo',
        'GetGuiResources',
        'GetKeyboardState',
        'GetKeyState',
        'GetMessageW',
        # Tooltips are located in the screen workspace; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getmonitorinfow
        'GetMonitorInfoW',
        'GetParent',
        # The table uses 32-bit system scroll ranges; Windows Vista and later.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getscrollinfo
        'GetScrollInfo',
        # Checks the actual boundaries of native strips before drawing; Windows Vista and later.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getscrollbarinfo
        'GetScrollBarInfo',
        'GetSysColor',
        'GetSystemMetrics',
        'GetUpdateRgn',
        # Frame checks are waiting for a new draw request; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getupdaterect
        'GetUpdateRect',
        'GetWindow',
        'GetWindowDC',
        'GetWindowLongPtrW',
        'GetWindowLongW',
        # Normal unattached window borders are available since Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getwindowplacement
        'GetWindowPlacement',
        'GetWindowRect',
        # Checking the mask of a rounded window before drawing; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getwindowrgn
        'GetWindowRgn',
        # Finds the system dialog of the specified owner; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getlastactivepopup
        'GetLastActivePopup',
        'GetWindowTextLengthW',
        'GetWindowTextW',
        # When restoring the owner, the window flow is checked; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getwindowthreadprocessid
        'GetWindowThreadProcessId',
        # Save system caret when buffered EDIT; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-hidecaret
        'HideCaret',
        # Checking whether the caret position is saved after redrawing; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getcaretpos
        'GetCaretPos',
        # Position of the system caret in the numeric field; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setcaretpos
        'SetCaretPos',
        'InflateRect',
        'InvalidateRect',
        'IsChild',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-isclipboardformatavailable
        'IsClipboardFormatAvailable',
        'IsDialogMessageW',
        'IsWindow',
        # GIF playback stops at collapsed windows; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-isiconic
        'IsIconic',
        # Resize retains the normal window borders; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-iszoomed
        'IsZoomed',
        'IsWindowEnabled',
        'IsWindowVisible',
        'LoadCursorW',
        'MapWindowPoints',
        'MoveWindow',
        # Wait for actual changeover messages without poll; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-msgwaitformultipleobjects
        'MsgWaitForMultipleObjects',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-monitorfrompoint
        'MonitorFromPoint',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-monitorfromrect
        'MonitorFromRect',
        # Screentip border check; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-monitorfromwindow
        'MonitorFromWindow',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-openclipboard
        'OpenClipboard',
        'PeekMessageW',
        'PostMessageW',
        # Full tree capture in rendering checks; available from Windows XP.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-printwindow
        'PrintWindow',
        'PtInRect',
        'PostQuitMessage',
        'PostThreadMessageW',
        'RedrawWindow',
        'RegisterClassExW',
        'RegisterClassW',
        # System message window with UTF-16 text; available since Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-messageboxw
        'MessageBoxW',
        'ReleaseCapture',
        'ReleaseDC',
        'ScreenToClient',
        'SendMessageW',
        'SendMessageTimeoutW',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setactivewindow
        'SetActiveWindow',
        'SetCapture',
        # Hand pointer for HyperlinkButton; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setcursor
        'SetCursor',
        'SetFocus',
        'SetKeyboardState',
        # A separate picker panel preserves the logical parent; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setparent
        'SetParent',
        # Mouse position checks use an invisible panel; available since Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setlayeredwindowattributes
        'SetLayeredWindowAttributes',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setscrollinfo
        'SetScrollInfo',
        # Scrolling ContentDialog; Windows Vista and later.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setscrollpos
        'SetScrollPos',
        'SetTimer',
        'SetWindowLongPtrW',
        'SetWindowLongW',
        'SetWindowPos',
        # Rounded area of the common drop-down bar; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setwindowrgn
        'SetWindowRgn',
        'SetWindowTextW',
        'ShowWindow',
        # Separate scrollbar for the long ContentDialog; Windows Vista.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-showscrollbar
        'ShowScrollBar',
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-showcaret
        'ShowCaret',
        'SystemParametersInfoW',
        'TrackMouseEvent',
        'TranslateMessage',
        'UnregisterClassW',
        'UpdateWindow',
        'ValidateRect',
        'KillTimer',
        # Checking the overlapping of the objective of moving panels by other windows; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-windowfrompoint
        'WindowFromPoint',
        # Independent comparison of screen geometry of backlight in tests; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-equalrect
        'EqualRect',
        # The properties pane is text of specified length without the C; Windows 2000 library.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-wsprintfw
        'wsprintfW',
        # Diagnostics of test raster differences without CRT; available from Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-wsprintfa
        'wsprintfA'
    ),

    # Uniscribe formats text and maps UTF-16 to coordinates; available from Windows 2000.
    # https://learn.microsoft.com/windows/win32/api/usp10/nf-usp10-scriptstringanalyse
    'usp10.dll': (
        'ScriptStringAnalyse',
        'ScriptStringFree',
        'ScriptString_pSize',
        'ScriptString_pLogAttr',
        'ScriptStringGetLogicalWidths',
        'ScriptStringCPtoX',
        'ScriptStringXtoCP',
        'ScriptStringOut'
    ),

    'gdi32.dll': (
        'BitBlt',
        'CreateCompatibleBitmap',
        'CreateCompatibleDC',
        'CreateDIBSection',
        'CombineRgn',
        'CreateFontIndirectW',
        'CreateFontW',
        'CreatePen',
        'CreateRectRgn',
        # Rounded area of drop-down panel; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-createroundrectrgn
        'CreateRoundRectRgn',
        'CreateSolidBrush',
        'DeleteDC',
        'DeleteObject',
        'Ellipse',
        # The rounded borders of the EDIT field do not enter the text area; Windows 2000 and later.
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-excludecliprect
        'ExcludeClipRect',
        # The color of the bar text takes into account the rounded segment and the base section; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-extselectcliprgn
        'ExtSelectClipRgn',
        'GdiFlush',
        'GetDeviceCaps',
        'GetDIBits',
        'GetObjectW',
        # A backup method of drawing an image; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getpixel
        'GetPixel',
        'GetStockObject',
        'GetTextExtentPoint32W',
        'GetTextMetricsW',
        'GetTextColor',
        'GetDCPenColor',
        # Restrict the image drawing to the refreshed area; Windows 2000 or earlier.
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getclipbox
        'GetClipBox',
        'GetDCBrushColor',
        'IntersectClipRect',
        'LineTo',
        # A backup way to draw the list expand arrow; available from Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-polyline
        'Polyline',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-ptvisible
        'PtVisible',
        'MoveToEx',
        'Rectangle',
        'RestoreDC',
        'RoundRect',
        'SaveDC',
        'SelectObject',
        'SetBkColor',
        'SetBkMode',
        'SetPixel',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-setpixelv
        'SetPixelV',
        'SetTextColor',
        'SetDCPenColor',
        'SetDCBrushColor',
        'TextOutW',
        # Checks for drawing area restriction and GDI state recovery; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-equalrgn
        'EqualRgn',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getbkcolor
        'GetBkColor',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getbkmode
        'GetBkMode',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getbrushorgex
        'GetBrushOrgEx',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getcliprgn
        'GetClipRgn',
        # Limits the scope of the partial redrawing pixel check; Windows 2000.
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getrgnbox
        'GetRgnBox',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getcurrentobject
        'GetCurrentObject',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getstretchbltmode
        'GetStretchBltMode',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-gettextalign
        'GetTextAlign',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-getviewportorgex
        'GetViewportOrgEx',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-offsetrgn
        'OffsetRgn',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-ptinregion
        'PtInRegion',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-selectcliprgn
        'SelectClipRgn',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-setbrushorgex
        'SetBrushOrgEx',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-setstretchbltmode
        'SetStretchBltMode',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-settextalign
        'SetTextAlign',
        # https://learn.microsoft.com/windows/win32/api/wingdi/nf-wingdi-setviewportorgex
        'SetViewportOrgEx'
    ),
}


class Image:
    """Bounded little-endian reads from PE headers and file-backed section data."""

    def __init__(self, path):
        """Read path into memory and initialize the RVA mappings populated by the header parser."""
        self.data = Path(path).read_bytes()
        self.headers = 0
        self.sections = []

    def require(self, offset, size):
        """Raise ValueError if the byte range [offset, offset + size) exceeds the file."""
        if offset < 0 or size < 0 or offset + size > len(self.data):
            raise ValueError(f"Malformed PE: file range {offset} + {size} is out of bounds.")

    def fields(self, format_string, offset):
        """Read one or more little-endian fields at a file offset, returning a tuple."""
        layout = struct.Struct("<" + format_string)
        self.require(offset, layout.size)
        return layout.unpack_from(self.data, offset)

    def rva(self, address, count):
        """Return the file offset of a contiguous mapped RVA range or raise ValueError."""
        if address < 0 or address + count > 1 << 32:
            raise ValueError("Malformed PE: RVA range exceeds 32 bits.")
        if address < self.headers:
            if address + count > self.headers:
                raise ValueError("Malformed PE: RVA range exceeds the headers.")
            offset = address
        else:
            for virtual_size, start, raw_size, file_offset in self.sections:
                relative = address - start
                if 0 <= relative < max(virtual_size, raw_size):
                    if relative + count > raw_size:
                        raise ValueError("Malformed PE: import RVA has no file data.")
                    offset = file_offset + relative
                    break
            else:
                raise ValueError(f"Malformed PE: unmapped RVA {address:#x}.")
        self.require(offset, count)
        return offset

    def string(self, address):
        """Read a NUL-terminated import name of at most 512 bytes inside one mapped region."""
        start = self.rva(address, 1)
        end = self.data.find(b"\0", start, start + 513)
        if end < 0:
            raise ValueError("Malformed PE: import string is too long.")
        self.rva(address, end - start + 1)
        return self.data[start:end].decode("ascii", errors="replace")


def audit(path, architecture="x86", profile="Windows7", skip_functions=False):
    """Validate path against the architecture and profile and return its import summary.

    skip_functions disables symbol allowlisting only. Invalid structures, DLLs and ordinals raise
    ValueError in both modes. All offsets are in bytes.
    """
    image = Image(path)
    if image.fields("H", 0)[0] != 0x5A4D:
        raise ValueError(f"{path} is not an MZ executable.")
    pe, = image.fields("I", 0x3c)
    if image.fields("I", pe)[0] != 0x4550:
        raise ValueError(f"{path} has no PE signature.")
    wide = architecture == "x64"
    machine, section_count = image.fields("HH", pe + 4)
    if machine != (0x8664 if wide else 0x14c):
        raise ValueError(f"{path} is not {architecture} (machine={machine}).")
    size, = image.fields("H", pe + 20)
    optional = pe + 24
    image.require(optional, size)
    if size < (240 if wide else 224) or image.fields("H", optional)[0] != (0x20b if wide else 0x10b):
        raise ValueError(f"{path} does not contain a complete optional header.")
    major, minor = image.fields("HH", optional + 48)
    subsystem, flags = image.fields("HH", optional + 68)
    if subsystem not in (2, 3):
        raise ValueError(f"{path} is not a Windows GUI/console application.")
    if (major, minor) > (6, 1):
        raise ValueError(f"{path} requires a subsystem newer than Windows 7 (6.1).")
    if profile == "Crt" and flags & 0x140 != 0x140:
        raise ValueError(f"{path} must enable ASLR and DEP in the CRT profile.")
    image.headers, = image.fields("I", optional + 60)
    directories = optional + (112 if wide else 96)
    if image.fields("I", directories - 4)[0] < 14:
        raise ValueError("Malformed PE: missing data directories.")
    if image.fields("I", directories + 13 * 8)[0]:
        raise ValueError(f"{path} has unaudited delay-load imports.")
    sections = optional + size
    image.require(sections, section_count * 40)
    image.sections = [image.fields("IIII", sections + index * 40 + 8)
                      for index in range(section_count)]
    imports, = image.fields("I", directories + 8)
    libraries = []
    count = 0
    if imports:
        for index in range(256):
            descriptor = image.rva(imports + index * 20, 20)
            original, _, _, name, first = image.fields("IIIII", descriptor)
            if not (original or name or first):
                break
            dll = image.string(name).lower()
            runtime = re.fullmatch(
                r"(?:ucrtbased?|msvcrt|sdl3|(?:vcruntime|msvcp)[0-9]+(?:_[0-9]+)?d?"
                r"|api-ms-win-crt-[a-z0-9-]+|winmm|imm32|setupapi|version)\.dll", dll)
            if dll not in KNOWN_IMPORTS and not (profile == "Crt" and runtime):
                raise ValueError(f"{path} imports prohibited DLL {dll}.")
            libraries.append(dll)
            check = profile == "Windows7" or dll in (
                "uiautomationcore.dll", "bcrypt.dll", "ntdll.dll", "oleaut32.dll")
            count += audit_thunks(image, original or first, wide, dll, check and not skip_functions)
        else:
            raise ValueError("Malformed PE: too many import descriptors.")
    return (f"{Path(path).name}: {architecture}, subsystem {major}.{minor}, "
            f"{count} imports; profile {profile}; {', '.join(libraries)}")


def audit_thunks(image, address, wide, dll, check_names):
    """Return the number of validated PE32 or PE32+ thunk entries for dll at the given RVA."""
    stride = 8 if wide else 4
    ordinal_bit = 1 << (stride * 8 - 1)
    ordinals = {"comctl32.dll": (410, 411, 412, 413), "oleaut32.dll": (4, 6, 7, 9, 26, 200, 201, 411)}
    for index in range(4096):
        offset = image.rva(address + index * stride, stride)
        value, = image.fields("Q" if wide else "I", offset)
        if not value:
            return index
        if value & ordinal_bit:
            if (value ^ ordinal_bit) not in ordinals.get(dll, ()):
                raise ValueError(f"PE imports an unaudited ordinal from {dll}.")
        else:
            if value > 0x7fffffff:
                raise ValueError("Malformed PE: import name RVA exceeds 31 bits.")
            image.rva(value, 3)
            name = image.string(value + 2)
            if check_names and name not in KNOWN_IMPORTS[dll]:
                raise ValueError(f"PE imports an unaudited function {dll}!{name}.")
    raise ValueError("Malformed PE: import table is too long.")
