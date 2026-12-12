// Not in the original: crash reporting to a Sentry / Breakpad compatible minidump intake. See
// CrashReport.h. Plain Win32 only (no STL, no heap of its own besides what WinINet and dbghelp
// do), because parts of it run in a crashing process.
#include <windows.h>
#include <wininet.h>
#include <dbghelp.h>
#include "CrashReport.h"

#include "BSLib/BSDebug.h"

#include <strsafe.h>

// CI passes /DOPENVSRO_RELEASE=\"openvsro@vX.Y.Z\" (targets.py option OPENVSRO_RELEASE).
#ifndef OPENVSRO_RELEASE
#define OPENVSRO_RELEASE "dev"
#endif

// The minidump URL used when the configuration names none (targets.py option CRASH_REPORT_URL;
// CI compiles the project's intake in). Empty: off unless configured.
#ifndef CRASH_REPORT_URL
#define CRASH_REPORT_URL ""
#endif

namespace {

const DWORD CRASHREPORT_TIMEOUT_MS = 10000;          // one upload attempt, and the wait for it
#ifdef CRASHREPORT_TEST_INTERVAL_MS
const DWORD CRASHREPORT_ASSERT_INTERVAL_MS = CRASHREPORT_TEST_INTERVAL_MS;  // test builds only
#else
const DWORD CRASHREPORT_ASSERT_INTERVAL_MS = 600000; // one assert report per site per 10 min
#endif
const DWORD CRASHREPORT_EXCEPTION_CODE = 0xE0435250; // the exception the assert dumps are taken in
const int   CRASHREPORT_MAX_SITES = 128;
const char  CRASHREPORT_BOUNDARY_PREFIX[] = "----OpenVSROCrashReport";

bool   s_bEnabled;
char   s_szURL[2048];
char   s_szModule[64];
char   s_szEnvironment[64];
char   s_szPendingDir[MAX_PATH];       // <base dir>\CrashReports\ (with the backslash)
HANDLE s_hUploadMutex;                 // one upload pass at a time
HANDLE s_hDumpMutex;                   // dbghelp.dll is single threaded
HANDLE s_hWakeEvent;                   // wakes the background uploader
DWORD  s_dwUploaderThreadID;           // the background uploader
volatile DWORD s_dwUploadNowThreadID;  // the latest "upload now" thread
volatile LONG  s_nFileCounter;

// ---------------------------------------------------------------------------------- strings
// Appends pszSrc to pszDst (cchDst characters in all); line breaks become spaces, so a value
// stays on its line of the .fields file.
void AppendClean(char* pszDst, size_t cchDst, const char* pszSrc)
{
    size_t n = 0;
    while (n < cchDst && pszDst[n])
        ++n;
    for (; pszSrc && *pszSrc && n + 1 < cchDst; ++pszSrc)
        pszDst[n++] = (*pszSrc == '\r' || *pszSrc == '\n') ? ' ' : *pszSrc;
    if (n < cchDst)
        pszDst[n] = 0;
}

void AddField(char* pszFields, size_t cchFields, const char* pszKey, const char* pszValue)
{
    AppendClean(pszFields, cchFields, pszKey);
    AppendClean(pszFields, cchFields, "=");
    AppendClean(pszFields, cchFields, pszValue);
    StringCchCatA(pszFields, cchFields, "\n");
}

void AddCommonFields(char* pszFields, size_t cchFields, const char* pszKind)
{
    pszFields[0] = 0;
    AddField(pszFields, cchFields, "release", OPENVSRO_RELEASE);
    AddField(pszFields, cchFields, "environment", s_szEnvironment);
    AddField(pszFields, cchFields, "module", s_szModule);
    AddField(pszFields, cchFields, "kind", pszKind);
}

// <pending dir><module>_<YYYYMMDD-hhmmss>_<pid>_<n>.dmp
bool MakePendingName(char* pszDump)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    LONG n = InterlockedIncrement(&s_nFileCounter);
    return SUCCEEDED(StringCchPrintfA(pszDump, MAX_PATH, "%s%s_%04d%02d%02d-%02d%02d%02d_%lu_%ld.dmp",
                                      s_szPendingDir, s_szModule, st.wYear, st.wMonth, st.wDay,
                                      st.wHour, st.wMinute, st.wSecond, GetCurrentProcessId(), n));
}

// <dump>.fields, written after the dump: from then on the dump is pending.
bool WriteFieldsFile(const char* pszDump, const char* pszFields)
{
    char szPath[MAX_PATH];
    if (FAILED(StringCchPrintfA(szPath, MAX_PATH, "%s.fields", pszDump)))
        return false;
    HANDLE hFile = CreateFileA(szPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return false;
    DWORD dwWritten = 0;
    DWORD dwLength = (DWORD)lstrlenA(pszFields);
    BOOL bOK = WriteFile(hFile, pszFields, dwLength, &dwWritten, NULL) && dwWritten == dwLength;
    CloseHandle(hFile);
    if (!bOK)
        DeleteFileA(szPath);
    return bOK != FALSE;
}

bool IsUploaderThread()
{
    DWORD dwID = GetCurrentThreadId();
    return dwID == s_dwUploaderThreadID || dwID == s_dwUploadNowThreadID;
}

// ---------------------------------------------------------------------------------- WinINet
typedef HINTERNET (WINAPI* PFN_INTERNETOPENA)(LPCSTR, DWORD, LPCSTR, LPCSTR, DWORD);
typedef BOOL (WINAPI* PFN_INTERNETSETOPTIONA)(HINTERNET, DWORD, LPVOID, DWORD);
typedef BOOL (WINAPI* PFN_INTERNETCRACKURLA)(LPCSTR, DWORD, DWORD, LPURL_COMPONENTSA);
typedef HINTERNET (WINAPI* PFN_INTERNETCONNECTA)(HINTERNET, LPCSTR, INTERNET_PORT, LPCSTR,
                                                 LPCSTR, DWORD, DWORD, DWORD_PTR);
typedef HINTERNET (WINAPI* PFN_HTTPOPENREQUESTA)(HINTERNET, LPCSTR, LPCSTR, LPCSTR, LPCSTR,
                                                 LPCSTR*, DWORD, DWORD_PTR);
typedef BOOL (WINAPI* PFN_HTTPSENDREQUESTEXA)(HINTERNET, LPINTERNET_BUFFERSA,
                                              LPINTERNET_BUFFERSA, DWORD, DWORD_PTR);
typedef BOOL (WINAPI* PFN_INTERNETWRITEFILE)(HINTERNET, LPCVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI* PFN_HTTPENDREQUESTA)(HINTERNET, LPINTERNET_BUFFERSA, DWORD, DWORD_PTR);
typedef BOOL (WINAPI* PFN_HTTPQUERYINFOA)(HINTERNET, DWORD, LPVOID, LPDWORD, LPDWORD);
typedef BOOL (WINAPI* PFN_INTERNETREADFILE)(HINTERNET, LPVOID, DWORD, LPDWORD);
typedef BOOL (WINAPI* PFN_INTERNETCLOSEHANDLE)(HINTERNET);

struct WININET_API
{
    PFN_INTERNETOPENA       pfnInternetOpenA;
    PFN_INTERNETSETOPTIONA  pfnInternetSetOptionA;
    PFN_INTERNETCRACKURLA   pfnInternetCrackUrlA;
    PFN_INTERNETCONNECTA    pfnInternetConnectA;
    PFN_HTTPOPENREQUESTA    pfnHttpOpenRequestA;
    PFN_HTTPSENDREQUESTEXA  pfnHttpSendRequestExA;
    PFN_INTERNETWRITEFILE   pfnInternetWriteFile;
    PFN_HTTPENDREQUESTA     pfnHttpEndRequestA;
    PFN_HTTPQUERYINFOA      pfnHttpQueryInfoA;
    PFN_INTERNETREADFILE    pfnInternetReadFile;
    PFN_INTERNETCLOSEHANDLE pfnInternetCloseHandle;
};

WININET_API s_net;  // filled under s_hUploadMutex

bool LoadWinInet()
{
    if (s_net.pfnInternetCloseHandle)
        return true;
    HMODULE h = LoadLibraryA("wininet.dll");
    if (!h)
        return false;
    WININET_API api;
    api.pfnInternetOpenA = (PFN_INTERNETOPENA)GetProcAddress(h, "InternetOpenA");
    api.pfnInternetSetOptionA = (PFN_INTERNETSETOPTIONA)GetProcAddress(h, "InternetSetOptionA");
    api.pfnInternetCrackUrlA = (PFN_INTERNETCRACKURLA)GetProcAddress(h, "InternetCrackUrlA");
    api.pfnInternetConnectA = (PFN_INTERNETCONNECTA)GetProcAddress(h, "InternetConnectA");
    api.pfnHttpOpenRequestA = (PFN_HTTPOPENREQUESTA)GetProcAddress(h, "HttpOpenRequestA");
    api.pfnHttpSendRequestExA = (PFN_HTTPSENDREQUESTEXA)GetProcAddress(h, "HttpSendRequestExA");
    api.pfnInternetWriteFile = (PFN_INTERNETWRITEFILE)GetProcAddress(h, "InternetWriteFile");
    api.pfnHttpEndRequestA = (PFN_HTTPENDREQUESTA)GetProcAddress(h, "HttpEndRequestA");
    api.pfnHttpQueryInfoA = (PFN_HTTPQUERYINFOA)GetProcAddress(h, "HttpQueryInfoA");
    api.pfnInternetReadFile = (PFN_INTERNETREADFILE)GetProcAddress(h, "InternetReadFile");
    api.pfnInternetCloseHandle =
        (PFN_INTERNETCLOSEHANDLE)GetProcAddress(h, "InternetCloseHandle");
    if (!api.pfnInternetOpenA || !api.pfnInternetSetOptionA || !api.pfnInternetCrackUrlA
        || !api.pfnInternetConnectA || !api.pfnHttpOpenRequestA || !api.pfnHttpSendRequestExA
        || !api.pfnInternetWriteFile || !api.pfnHttpEndRequestA || !api.pfnHttpQueryInfoA
        || !api.pfnInternetReadFile || !api.pfnInternetCloseHandle)
    {
        return false;
    }
    s_net = api;
    return true;
}

// The parts of the URL InternetConnect / HttpOpenRequest need.
struct TARGET_URL
{
    char          szHost[256];
    char          szObject[2048];  // path + query
    INTERNET_PORT nPort;
    bool          bSecure;
};

bool CrackURL(TARGET_URL* pTarget)
{
    char szPath[2048];
    char szExtra[2048];
    URL_COMPONENTSA uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = pTarget->szHost;
    uc.dwHostNameLength = sizeof(pTarget->szHost);
    uc.lpszUrlPath = szPath;
    uc.dwUrlPathLength = sizeof(szPath);
    uc.lpszExtraInfo = szExtra;
    uc.dwExtraInfoLength = sizeof(szExtra);
    if (!s_net.pfnInternetCrackUrlA(s_szURL, 0, 0, &uc))
        return false;
    if (uc.nScheme != INTERNET_SCHEME_HTTP && uc.nScheme != INTERNET_SCHEME_HTTPS)
        return false;
    pTarget->bSecure = uc.nScheme == INTERNET_SCHEME_HTTPS;
    pTarget->nPort = uc.nPort;
    return SUCCEEDED(StringCchPrintfA(pTarget->szObject, sizeof(pTarget->szObject), "%s%s",
                                      szPath[0] ? szPath : "/", szExtra));
}

// The multipart part of one form field.
bool AppendFieldPart(char* pszBody, size_t cchBody, const char* pszBoundary, const char* pszKey,
                     const char* pszValue)
{
    return SUCCEEDED(StringCchPrintfA(pszBody + lstrlenA(pszBody), cchBody - lstrlenA(pszBody),
                                      "--%s\r\nContent-Disposition: form-data; name=\"%s\"\r\n\r\n"
                                      "%s\r\n",
                                      pszBoundary, pszKey, pszValue));
}

bool FileContains(HANDLE hFile, const char* pszPattern)
{
    size_t cchPattern = (size_t)lstrlenA(pszPattern);
    char buf[16384];
    size_t nKeep = 0;
    SetFilePointer(hFile, 0, NULL, FILE_BEGIN);
    for (;;)
    {
        DWORD dwRead = 0;
        if (!ReadFile(hFile, buf + nKeep, (DWORD)(sizeof(buf) - nKeep), &dwRead, NULL) || !dwRead)
            break;
        size_t n = nKeep + dwRead;
        for (size_t i = 0; i + cchPattern <= n; ++i)
        {
            if (buf[i] == pszPattern[0] && memcmp(buf + i, pszPattern, cchPattern) == 0)
            {
                SetFilePointer(hFile, 0, NULL, FILE_BEGIN);
                return true;
            }
        }
        // keep the last cchPattern - 1 bytes: a match across two reads
        nKeep = n < cchPattern - 1 ? n : cchPattern - 1;
        memmove(buf, buf + n - nKeep, nKeep);
    }
    SetFilePointer(hFile, 0, NULL, FILE_BEGIN);
    return false;
}

// A multipart boundary that does not occur in the dump. A fixed one would: a minidump holds the
// stacks of all threads, the uploader's (with its last request) included.
bool MakeBoundary(char* pszBoundary, size_t cchBoundary, HANDLE hFile)
{
    for (int nTry = 0; nTry < 8; ++nTry)
    {
        LARGE_INTEGER qpc;
        QueryPerformanceCounter(&qpc);
        DWORD dwA = qpc.LowPart ^ (GetCurrentThreadId() << 16) ^ (DWORD)nTry;
        DWORD dwB = GetTickCount() * 2654435761u ^ qpc.HighPart ^ GetCurrentProcessId();
        StringCchPrintfA(pszBoundary, cchBoundary, "%s%08lx%08lx", CRASHREPORT_BOUNDARY_PREFIX,
                         dwA, dwB);
        if (!FileContains(hFile, pszBoundary))
            return true;
    }
    return false;
}

// Sends one dump with the fields of its .fields file (key=value lines). Returns the HTTP status,
// 0 when no answer came (no connection, time-out).
DWORD UploadDump(HINTERNET hConnect, const TARGET_URL& target, const char* pszDump,
                 char* pszFields)
{
    HANDLE hFile = CreateFileA(pszDump, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return 0;
    char szBoundary[64];
    if (!MakeBoundary(szBoundary, sizeof(szBoundary), hFile))
    {
        CloseHandle(hFile);
        return 0;
    }

    // the parts before the file: one per field, then the file's part header
    char szHead[8192];
    szHead[0] = 0;
    for (char* pLine = pszFields; *pLine;)
    {
        char* pEnd = pLine;
        while (*pEnd && *pEnd != '\n')
            ++pEnd;
        char cEnd = *pEnd;
        *pEnd = 0;
        char* pEq = pLine;
        while (*pEq && *pEq != '=')
            ++pEq;
        if (*pEq == '=' && pEq != pLine)
        {
            *pEq = 0;
            if (pEnd > pLine && pEnd[-1] == '\r')
                pEnd[-1] = 0;
            bool bOK = AppendFieldPart(szHead, sizeof(szHead), szBoundary, pLine, pEq + 1);
            *pEq = '=';
            if (!bOK)
            {
                CloseHandle(hFile);
                return 0;
            }
        }
        *pEnd = cEnd;
        pLine = cEnd ? pEnd + 1 : pEnd;
    }
    if (FAILED(StringCchPrintfA(szHead + lstrlenA(szHead), sizeof(szHead) - lstrlenA(szHead),
                                "--%s\r\nContent-Disposition: form-data; "
                                "name=\"upload_file_minidump\"; filename=\"minidump.dmp\"\r\n"
                                "Content-Type: application/octet-stream\r\n\r\n",
                                szBoundary)))
    {
        CloseHandle(hFile);
        return 0;
    }
    char szTail[96];
    StringCchPrintfA(szTail, sizeof(szTail), "\r\n--%s--\r\n", szBoundary);
    char szHeaders[160];
    StringCchPrintfA(szHeaders, sizeof(szHeaders),
                     "Content-Type: multipart/form-data; boundary=%s\r\n", szBoundary);

    DWORD dwFileSize = GetFileSize(hFile, NULL);
    DWORD dwHead = (DWORD)lstrlenA(szHead);
    DWORD dwTail = (DWORD)lstrlenA(szTail);

    DWORD dwStatus = 0;
    DWORD dwFlags = INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_UI
                  | INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_PRAGMA_NOCACHE
                  | INTERNET_FLAG_KEEP_CONNECTION;
    if (target.bSecure)
        dwFlags |= INTERNET_FLAG_SECURE;
    HINTERNET hRequest = s_net.pfnHttpOpenRequestA(hConnect, "POST", target.szObject, NULL, NULL,
                                                   NULL, dwFlags, 0);
    if (hRequest)
    {
        INTERNET_BUFFERSA ib;
        memset(&ib, 0, sizeof(ib));
        ib.dwStructSize = sizeof(ib);
        ib.lpcszHeader = szHeaders;
        ib.dwHeadersLength = (DWORD)lstrlenA(szHeaders);
        ib.dwBufferTotal = dwHead + dwFileSize + dwTail;
        if (s_net.pfnHttpSendRequestExA(hRequest, &ib, NULL, 0, 0))
        {
            DWORD dwWritten = 0;
            bool bOK = s_net.pfnInternetWriteFile(hRequest, szHead, dwHead, &dwWritten)
                    && dwWritten == dwHead;
            char buf[16384];
            DWORD dwLeft = dwFileSize;
            while (bOK && dwLeft)
            {
                DWORD dwRead = 0;
                if (!ReadFile(hFile, buf, dwLeft < sizeof(buf) ? dwLeft : sizeof(buf), &dwRead,
                              NULL) || !dwRead)
                {
                    bOK = false;
                    break;
                }
                bOK = s_net.pfnInternetWriteFile(hRequest, buf, dwRead, &dwWritten)
                   && dwWritten == dwRead;
                dwLeft -= dwRead;
            }
            if (bOK)
            {
                bOK = s_net.pfnInternetWriteFile(hRequest, szTail, dwTail, &dwWritten)
                   && dwWritten == dwTail;
            }
            if (bOK && s_net.pfnHttpEndRequestA(hRequest, NULL, 0, 0))
            {
                DWORD dwSize = sizeof(dwStatus);
                if (!s_net.pfnHttpQueryInfoA(hRequest, HTTP_QUERY_STATUS_CODE
                                             | HTTP_QUERY_FLAG_NUMBER, &dwStatus, &dwSize, NULL))
                {
                    dwStatus = 0;
                }
                // drain the answer, so the connection can be reused
                DWORD dwRead = 0;
                while (s_net.pfnInternetReadFile(hRequest, buf, sizeof(buf), &dwRead) && dwRead)
                    ;
            }
        }
        s_net.pfnInternetCloseHandle(hRequest);
    }
    CloseHandle(hFile);
    return dwStatus;
}

// Sends every pending dump of this module; deletes a dump and its .fields after a 2xx answer.
// Stops at the first dump that got no answer at all (the network is gone).
void UploadPending(DWORD dwMutexWait)
{
    DWORD dwWait = WaitForSingleObject(s_hUploadMutex, dwMutexWait);
    if (dwWait != WAIT_OBJECT_0 && dwWait != WAIT_ABANDONED)
        return;

    char szPattern[MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE hFind = INVALID_HANDLE_VALUE;
    if (SUCCEEDED(StringCchPrintfA(szPattern, MAX_PATH, "%s%s_*.dmp.fields", s_szPendingDir,
                                   s_szModule)))
    {
        hFind = FindFirstFileA(szPattern, &fd);
    }
    TARGET_URL target;
    if (hFind != INVALID_HANDLE_VALUE && LoadWinInet() && CrackURL(&target))
    {
        HINTERNET hNet = s_net.pfnInternetOpenA("OpenVSRO-CrashReport/1.0",
                                                INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
        HINTERNET hConnect = NULL;
        if (hNet)
        {
            DWORD dwTimeout = CRASHREPORT_TIMEOUT_MS;
            s_net.pfnInternetSetOptionA(hNet, INTERNET_OPTION_CONNECT_TIMEOUT, &dwTimeout, 4);
            s_net.pfnInternetSetOptionA(hNet, INTERNET_OPTION_SEND_TIMEOUT, &dwTimeout, 4);
            s_net.pfnInternetSetOptionA(hNet, INTERNET_OPTION_RECEIVE_TIMEOUT, &dwTimeout, 4);
            s_net.pfnInternetSetOptionA(hNet, INTERNET_OPTION_DATA_SEND_TIMEOUT, &dwTimeout, 4);
            s_net.pfnInternetSetOptionA(hNet, INTERNET_OPTION_DATA_RECEIVE_TIMEOUT, &dwTimeout,
                                        4);
            hConnect = s_net.pfnInternetConnectA(hNet, target.szHost, target.nPort, NULL, NULL,
                                                 INTERNET_SERVICE_HTTP, 0, 0);
        }
        if (hConnect)
        {
            do
            {
                char szFieldsPath[MAX_PATH];
                char szDump[MAX_PATH];
                if (FAILED(StringCchPrintfA(szFieldsPath, MAX_PATH, "%s%s", s_szPendingDir,
                                            fd.cFileName)))
                {
                    continue;
                }
                StringCchCopyA(szDump, MAX_PATH, szFieldsPath);
                szDump[lstrlenA(szDump) - 7] = 0;  // without ".fields"
                if (GetFileAttributesA(szDump) == INVALID_FILE_ATTRIBUTES)
                {
                    DeleteFileA(szFieldsPath);  // the dump is gone
                    continue;
                }

                char szFields[4096];
                szFields[0] = 0;
                HANDLE hFile = CreateFileA(szFieldsPath, GENERIC_READ, FILE_SHARE_READ, NULL,
                                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
                if (hFile == INVALID_HANDLE_VALUE)
                    continue;
                DWORD dwRead = 0;
                ReadFile(hFile, szFields, sizeof(szFields) - 1, &dwRead, NULL);
                szFields[dwRead] = 0;
                CloseHandle(hFile);

                DWORD dwStatus = UploadDump(hConnect, target, szDump, szFields);
                if (dwStatus >= 200 && dwStatus < 300)
                {
                    DeleteFileA(szDump);
                    DeleteFileA(szFieldsPath);
                }
                else if (dwStatus == 0)
                {
                    break;
                }
            } while (FindNextFileA(hFind, &fd));
            s_net.pfnInternetCloseHandle(hConnect);
        }
        if (hNet)
            s_net.pfnInternetCloseHandle(hNet);
    }
    if (hFind != INVALID_HANDLE_VALUE)
        FindClose(hFind);
    ReleaseMutex(s_hUploadMutex);
}

DWORD WINAPI UploaderThread(LPVOID)
{
    for (;;)
    {
        WaitForSingleObject(s_hWakeEvent, INFINITE);
        UploadPending(INFINITE);
    }
}

DWORD WINAPI UploadNowThread(LPVOID)
{
    UploadPending(CRASHREPORT_TIMEOUT_MS);
    return 0;
}

// Sends the pending dumps on a new thread and waits for it at most 10 seconds. A dump it could
// not send stays pending.
void UploadNowAndWait()
{
    if (IsUploaderThread())
        return;  // a crash or an assert inside an upload: the next start sends it
    DWORD dwThreadID = 0;
    HANDLE hThread = CreateThread(NULL, 0, UploadNowThread, NULL, CREATE_SUSPENDED, &dwThreadID);
    if (!hThread)
        return;
    s_dwUploadNowThreadID = dwThreadID;
    ResumeThread(hThread);
    if (WaitForSingleObject(hThread, CRASHREPORT_TIMEOUT_MS) == WAIT_OBJECT_0)
        InterlockedCompareExchange((volatile LONG*)&s_dwUploadNowThreadID, 0, (LONG)dwThreadID);
    CloseHandle(hThread);
}

// ---------------------------------------------------------------------------------- dumps
typedef BOOL (WINAPI* PFN_MINIDUMPWRITEDUMP_CR)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
                                                PMINIDUMP_EXCEPTION_INFORMATION,
                                                PMINIDUMP_USER_STREAM_INFORMATION,
                                                PMINIDUMP_CALLBACK_INFORMATION);

bool WriteMiniDump(const char* pszPath, EXCEPTION_POINTERS* pExceptionInfo)
{
    static PFN_MINIDUMPWRITEDUMP_CR s_pfnWriteDump;
    if (!s_pfnWriteDump)
    {
        HMODULE hDbgHelp = BSLoadDbgHelp();
        if (hDbgHelp)
        {
            s_pfnWriteDump =
                (PFN_MINIDUMPWRITEDUMP_CR)GetProcAddress(hDbgHelp, "MiniDumpWriteDump");
        }
        if (!s_pfnWriteDump)
            return false;
    }
    HANDLE hFile = CreateFileA(pszPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return false;
    MINIDUMP_EXCEPTION_INFORMATION mei;
    mei.ThreadId = GetCurrentThreadId();
    mei.ExceptionPointers = pExceptionInfo;
    mei.ClientPointers = FALSE;
    WaitForSingleObject(s_hDumpMutex, INFINITE);
    BOOL bOK = s_pfnWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, MiniDumpNormal,
                              &mei, NULL, NULL);
    ReleaseMutex(s_hDumpMutex);
    CloseHandle(hFile);
    if (!bOK)
        DeleteFileA(pszPath);
    return bOK != FALSE;
}

struct DUMP_REQUEST
{
    const char* pszPath;
    bool        bWritten;
};

LONG AssertDumpFilter(EXCEPTION_POINTERS* pExceptionInfo, DUMP_REQUEST* pRequest)
{
    pRequest->bWritten = WriteMiniDump(pRequest->pszPath, pExceptionInfo);
    return EXCEPTION_EXECUTE_HANDLER;
}

// A minidump of the calling thread, taken in a raised exception like the original assert dumps
// (BSAssertFail throws "oops" for the same purpose).
bool WriteAssertDump(const char* pszPath)
{
    DUMP_REQUEST request = { pszPath, false };
    __try
    {
        RaiseException(CRASHREPORT_EXCEPTION_CODE, 0, 0, NULL);
    }
    __except (AssertDumpFilter(GetExceptionInformation(), &request))
    {
    }
    return request.bWritten;
}

// ---------------------------------------------------------------------------------- throttle
struct ASSERT_SITE
{
    DWORD dwKey;
    DWORD dwLastSent;
    LONG  nSuppressed;
};

ASSERT_SITE   s_aSites[CRASHREPORT_MAX_SITES];
int           s_nSites;
volatile LONG s_nSiteLock;

DWORD SiteKey(const char* pszFile, int nLine, void* pSite)
{
    if (!pszFile)
        return (DWORD)(DWORD_PTR)pSite;
    DWORD dwHash = 2166136261u;  // FNV-1a over the file name and the line
    for (const char* p = pszFile; *p; ++p)
        dwHash = (dwHash ^ (BYTE)*p) * 16777619u;
    for (int i = 0; i < 4; ++i)
        dwHash = (dwHash ^ (BYTE)(nLine >> (i * 8))) * 16777619u;
    return dwHash;
}

// true: report this assert, *pnSuppressed = the repeats of its site since the last report.
bool PassThrottle(DWORD dwKey, LONG* pnSuppressed)
{
    while (InterlockedExchange(&s_nSiteLock, 1))
        Sleep(0);
    DWORD dwNow = GetTickCount();
    bool bReport = true;
    int nFound = -1;
    for (int i = 0; i < s_nSites; ++i)
    {
        if (s_aSites[i].dwKey == dwKey)
        {
            nFound = i;
            break;
        }
    }
    if (nFound >= 0)
    {
        ASSERT_SITE& site = s_aSites[nFound];
        if (dwNow - site.dwLastSent < CRASHREPORT_ASSERT_INTERVAL_MS)
        {
            ++site.nSuppressed;
            bReport = false;
        }
        else
        {
            *pnSuppressed = site.nSuppressed;
            site.nSuppressed = 0;
            site.dwLastSent = dwNow;
        }
    }
    else
    {
        int nSlot = s_nSites;
        if (nSlot < CRASHREPORT_MAX_SITES)
        {
            ++s_nSites;
        }
        else
        {
            // the table is full: the site reported longest ago makes room
            nSlot = 0;
            for (int i = 1; i < CRASHREPORT_MAX_SITES; ++i)
            {
                if (dwNow - s_aSites[i].dwLastSent > dwNow - s_aSites[nSlot].dwLastSent)
                    nSlot = i;
            }
        }
        s_aSites[nSlot].dwKey = dwKey;
        s_aSites[nSlot].dwLastSent = dwNow;
        s_aSites[nSlot].nSuppressed = 0;
        *pnSuppressed = 0;
    }
    InterlockedExchange(&s_nSiteLock, 0);
    return bReport;
}

// "sro_client.exe+0x1A2B3C" for a code address.
void FormatCodeAddress(char* pszOut, size_t cchOut, void* pAddress)
{
    MEMORY_BASIC_INFORMATION mbi;
    char szModule[MAX_PATH];
    if (VirtualQuery(pAddress, &mbi, sizeof(mbi)) && mbi.AllocationBase
        && GetModuleFileNameA((HMODULE)mbi.AllocationBase, szModule, MAX_PATH))
    {
        const char* pszName = szModule;
        for (const char* p = szModule; *p; ++p)
        {
            if (*p == '\\' || *p == '/')
                pszName = p + 1;
        }
        StringCchPrintfA(pszOut, cchOut, "%s+0x%lX", pszName,
                         (DWORD)((DWORD_PTR)pAddress - (DWORD_PTR)mbi.AllocationBase));
    }
    else
    {
        StringCchPrintfA(pszOut, cchOut, "0x%08lX", (DWORD_PTR)pAddress);
    }
}

} // namespace

void CrashReport_Configure(const char* pszURL, const char* pszModule, const char* pszEnvironment,
                           const char* pszBaseDir)
{
    // a configured value wins; "off" / "0" turn it off; none: the compiled-in default
    if (!pszURL || !*pszURL)
        pszURL = CRASH_REPORT_URL;
    else if (lstrcmpiA(pszURL, "off") == 0 || lstrcmpA(pszURL, "0") == 0)
        return;
    if (s_bEnabled || !*pszURL || !pszModule || !*pszModule || !pszBaseDir)
        return;
    if (FAILED(StringCchCopyA(s_szURL, sizeof(s_szURL), pszURL))
        || FAILED(StringCchCopyA(s_szModule, sizeof(s_szModule), pszModule))
        || FAILED(StringCchCopyA(s_szEnvironment, sizeof(s_szEnvironment),
                                 pszEnvironment && *pszEnvironment ? pszEnvironment
                                                                   : "production")))
    {
        return;
    }
    size_t cchBase = (size_t)lstrlenA(pszBaseDir);
    const char* pszSlash = cchBase && (pszBaseDir[cchBase - 1] == '\\'
                                       || pszBaseDir[cchBase - 1] == '/') ? "" : "\\";
    if (FAILED(StringCchPrintfA(s_szPendingDir, MAX_PATH, "%s%sCrashReports\\", pszBaseDir,
                                pszSlash)))
    {
        return;
    }
    CreateDirectoryA(s_szPendingDir, NULL);
    s_hUploadMutex = CreateMutexA(NULL, FALSE, NULL);
    s_hDumpMutex = CreateMutexA(NULL, FALSE, NULL);
    // signalled: the uploader first sends what a previous run left behind
    s_hWakeEvent = CreateEventA(NULL, FALSE, TRUE, NULL);
    if (!s_hUploadMutex || !s_hDumpMutex || !s_hWakeEvent)
        return;
    HANDLE hThread = CreateThread(NULL, 0, UploaderThread, NULL, CREATE_SUSPENDED,
                                  &s_dwUploaderThreadID);
    if (!hThread)
        return;
    s_bEnabled = true;
    ResumeThread(hThread);
    CloseHandle(hThread);
}

bool CrashReport_IsEnabled()
{
    return s_bEnabled;
}

void CrashReport_SubmitCrashDump(const char* pszDumpFile)
{
    if (!s_bEnabled || !pszDumpFile)
        return;
    char szDump[MAX_PATH];
    if (!MakePendingName(szDump) || !CopyFileA(pszDumpFile, szDump, FALSE))
        return;
    char szFields[512];
    AddCommonFields(szFields, sizeof(szFields), "crash");
    if (!WriteFieldsFile(szDump, szFields))
    {
        DeleteFileA(szDump);
        return;
    }
    UploadNowAndWait();
}

void CrashReport_SubmitException(EXCEPTION_POINTERS* pExceptionInfo)
{
    if (!s_bEnabled || !pExceptionInfo || IsUploaderThread())
        return;
    char szDump[MAX_PATH];
    if (!MakePendingName(szDump) || !WriteMiniDump(szDump, pExceptionInfo))
        return;
    char szFields[512];
    AddCommonFields(szFields, sizeof(szFields), "crash");
    if (!WriteFieldsFile(szDump, szFields))
    {
        DeleteFileA(szDump);
        return;
    }
    UploadNowAndWait();
}

void CrashReport_ReportAssert(const char* pszFile, int nLine, const char* pszText, void* pSite,
                              bool bWait)
{
    if (!s_bEnabled || IsUploaderThread())
        return;
    LONG nSuppressed = 0;
    if (!PassThrottle(SiteKey(pszFile, nLine, pSite), &nSuppressed))
        return;
    char szDump[MAX_PATH];
    if (!MakePendingName(szDump) || !WriteAssertDump(szDump))
        return;

    char szFields[2048];
    char szValue[MAX_PATH + 32];
    AddCommonFields(szFields, sizeof(szFields), "assert");
    if (pszFile)
    {
        AddField(szFields, sizeof(szFields), "assert_text", pszText ? pszText : "");
        AddField(szFields, sizeof(szFields), "assert_file", pszFile);
        StringCchPrintfA(szValue, sizeof(szValue), "%d", nLine);
        AddField(szFields, sizeof(szFields), "assert_line", szValue);
    }
    else
    {
        // BSAssertFail has no text, file or line: the call site
        FormatCodeAddress(szValue, sizeof(szValue), pSite);
        AddField(szFields, sizeof(szFields), "assert_text", pszText ? pszText : "BSAssertFail");
        AddField(szFields, sizeof(szFields), "assert_file", szValue);
        AddField(szFields, sizeof(szFields), "assert_line", "0");
    }
    StringCchPrintfA(szValue, sizeof(szValue), "%ld", nSuppressed);
    AddField(szFields, sizeof(szFields), "suppressed_count", szValue);
    if (!WriteFieldsFile(szDump, szFields))
    {
        DeleteFileA(szDump);
        return;
    }
    if (bWait)
        UploadNowAndWait();
    else
        SetEvent(s_hWakeEvent);
}
