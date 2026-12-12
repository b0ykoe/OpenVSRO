#pragma once

#include <windows.h>

// Functions of the server application layer used by the server data code.

// LogPrintf (0x41d790): formats into 8 KB and posts the line (SERVER_CONTROL_LOG) to the
// application's completion port, from where it reaches the log receiver (server window, console,
// event log). Dropped while there is no engine or neither window nor port. FALSE (after an
// assert) when the text does not fit. The high byte of dwFlags is the level (LogLevel_ToString).
int LogPrintf(DWORD dwFlags, const char* pszFormat, ...);

// LoadLibraryA of a DLL that comes without source (not in the originals): a failure is logged with
// its reason, above all that the DLL is made for the other kind of process (the known ones are all
// 32-bit, an x64 server cannot use them). The last error is kept.
HMODULE LoadServerDll(const char* pszDll);

// StrCmpI_Locale (0x41f430): CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE)
// minus 2, so 0 means equal. The length of psz2 is taken first.
int StrCmpI_Locale(const char* psz1, const char* psz2);

// The same comparison inlined in many places: CSTR_EQUAL (2) when equal.
inline int CompareNoCase(const char* psz1, const char* psz2)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE, psz1, n1, psz2, n2);
}
