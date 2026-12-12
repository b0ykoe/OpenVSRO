#pragma once

#include <windows.h>
#include <stdarg.h>
#include <stdio.h>

// The message boxes of the file managers. Not in the original: in a server without a window
// (console mode sets OPENVSRO_HEADLESS, ServerConsole_Open; a NO_UI build never has one) nobody
// could close them, so the text goes to the error output. Most errors do not get this far there:
// the server's handler (IFileManager::SetCallback) takes them.
inline int FMMessageBox(HWND hWnd, const char* pszText, const char* pszCaption, UINT uType)
{
#ifndef OPENVSRO_NO_UI
    if (!GetEnvironmentVariableA("OPENVSRO_HEADLESS", NULL, 0))
        return MessageBoxA(hWnd, pszText, pszCaption, uType);
#else
    (void)hWnd;
    (void)uType;
#endif
    fprintf(stderr, "[GFXFileManager] %s: %s\n", pszCaption ? pszCaption : "",
            pszText ? pszText : "");
    return IDOK;
}

#ifdef OPENVSRO_NO_UI
// wsprintfA is in USER32. The formats used here mean the same to printf.
inline int __cdecl FMPrintf(char* pszOut, const char* pszFormat, ...)
{
    va_list args;
    va_start(args, pszFormat);
    int nLength = _vsnprintf(pszOut, 1024, pszFormat, args);
    va_end(args);
    return nLength;
}
#define wsprintfA FMPrintf
#endif
