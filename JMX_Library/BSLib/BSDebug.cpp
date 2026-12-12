#include <windows.h>
#include <dbghelp.h>   // before BSDebug.h, which then declares g_pfnMiniDumpWriteDump
#include "BSDebug.h"

#include <eh.h>
#include <mbstring.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <strsafe.h>

#include "BSLib/BSAlloc.h"
#include "BSLib/CrashReport.h"   // not in the original

// Not <intrin.h>: after <strsafe.h> it warns about the deprecated string functions it declares.
extern "C" void* _ReturnAddress();
#pragma intrinsic(_ReturnAddress)

#ifdef JMX_FRAMEWORK_2011
#include "BSLib/Util/StringUtil.h"
#endif

DWORD g_dwBSDebugFlags[2] = { 0x112, 0x12A };
BOOL  g_bBSDebugAsserted = FALSE;
char  g_szBSDebugError[4096];

static PFN_BSASSERT_CALLBACK g_pfnAssertCallback;
static PFN_BSDEBUG_OUTPUT g_pfnDebugOutput;
static char* g_pszCallStack;                // output of the stack walk filter
static bool  g_bDbgHelpLoaded;
static bool  g_bDbgHelpFailed;
static HMODULE g_hDbgHelp;

// The functions that take addresses have another name for 64-bit ones; <dbghelp.h> maps the types.
#ifdef _WIN64
#define DBGHELP_NAME(name) name "64"
#else
#define DBGHELP_NAME(name) name
#endif

typedef BOOL  (WINAPI* PFN_STACKWALK)(DWORD, HANDLE, HANDLE, LPSTACKFRAME, PVOID,
                                      PREAD_PROCESS_MEMORY_ROUTINE,
                                      PFUNCTION_TABLE_ACCESS_ROUTINE,
                                      PGET_MODULE_BASE_ROUTINE, PTRANSLATE_ADDRESS_ROUTINE);
typedef BOOL  (WINAPI* PFN_SYMINITIALIZE)(HANDLE, PCSTR, BOOL);
typedef DWORD (WINAPI* PFN_SYMSETOPTIONS)(DWORD);
typedef DWORD (WINAPI* PFN_SYMGETOPTIONS)();
typedef DWORD (WINAPI* PFN_UNDECORATESYMBOLNAME)(PCSTR, PSTR, DWORD, DWORD);
typedef BOOL  (WINAPI* PFN_SYMGETLINEFROMADDR)(HANDLE, DWORD_PTR, PDWORD, PIMAGEHLP_LINE);
typedef BOOL  (WINAPI* PFN_SYMGETSYMFROMADDR)(HANDLE, DWORD_PTR, PDWORD_PTR, PIMAGEHLP_SYMBOL);
typedef BOOL  (WINAPI* PFN_SYMGETMODULEINFO)(HANDLE, DWORD_PTR, PIMAGEHLP_MODULE);

PFN_MINIDUMPWRITEDUMP                 g_pfnMiniDumpWriteDump;
static PFN_STACKWALK                  g_pfnStackWalk;
static PFUNCTION_TABLE_ACCESS_ROUTINE g_pfnSymFunctionTableAccess;
static PGET_MODULE_BASE_ROUTINE       g_pfnSymGetModuleBase;
static PFN_SYMINITIALIZE              g_pfnSymInitialize;
static PFN_SYMSETOPTIONS              g_pfnSymSetOptions;
static PFN_SYMGETOPTIONS              g_pfnSymGetOptions;
static PFN_UNDECORATESYMBOLNAME       g_pfnUnDecorateSymbolName;
static PFN_SYMGETLINEFROMADDR         g_pfnSymGetLineFromAddr;
static PFN_SYMGETSYMFROMADDR          g_pfnSymGetSymFromAddr;
static PFN_SYMGETMODULEINFO           g_pfnSymGetModuleInfo;

C_ASSERT(sizeof(IMAGEHLP_MODULE) == 572);
C_ASSERT(sizeof(STACKFRAME) == 0xA4);

void BSDebugSetFlags(DWORD dwWithDebugger, DWORD dwWithoutDebugger)
{
    g_dwBSDebugFlags[0] = dwWithDebugger;
    g_dwBSDebugFlags[1] = dwWithoutDebugger;
}

void BSDebugSetAssertCallback(PFN_BSASSERT_CALLBACK pfn)
{
    g_pfnAssertCallback = pfn;
}

static void BuildSymbolSearchPath(char* pszPath)
{
    char* pszEnv;
    size_t cch;
    char szWinDir[260];

    StringCchCatA(pszPath, 260, "\\.");

    if (!_dupenv_s(&pszEnv, &cch, "_NT_SYMBOL_PATH") && pszEnv)
    {
        StringCchCatA(pszPath, 260, ";");
        StringCchCatA(pszPath, 260, pszEnv);
        free(pszEnv);
    }
    if (!_dupenv_s(&pszEnv, &cch, "_NT_ALT_SYMBOL_PATH") && pszEnv)
    {
        StringCchCatA(pszPath, 260, ";");
        StringCchCatA(pszPath, 260, pszEnv);
        free(pszEnv);
    }
    if (!_dupenv_s(&pszEnv, &cch, "SYSTEMROOT") && pszEnv)
    {
        StringCchCatA(pszPath, 260, ";");
        StringCchCatA(pszPath, 260, pszEnv);
        StringCchCatA(pszPath, 260, ";");
        StringCchCatA(pszPath, 260, pszEnv);
        StringCchCatA(pszPath, 260, "\\System32");
        free(pszEnv);
    }
    else
    {
        if (!GetWindowsDirectoryA(szWinDir, 259))
            return;
        StringCchCatA(pszPath, 260, ";");
        StringCchCatA(pszPath, 260, szWinDir);
        StringCchCatA(pszPath, 260, ";");
        StringCchCatA(pszPath, 260, szWinDir);
        StringCchCatA(pszPath, 260, "\\System");
    }
}

HMODULE BSLoadDbgHelp()
{
    HMODULE hModule = LoadLibraryA("dbghelp.dll");
#ifdef _WIN64
    // Next to the servers is the 32-bit one of the originals, which hides that of Windows.
    if (!hModule)
    {
        char szPath[MAX_PATH + 16];
        UINT nLength = GetSystemDirectoryA(szPath, MAX_PATH);
        if (nLength && nLength < MAX_PATH)
        {
            StringCchCatA(szPath, sizeof(szPath), "\\dbghelp.dll");
            hModule = LoadLibraryA(szPath);
        }
    }
#endif
    return hModule;
}

bool BSDebugLoadDbgHelp()
{
    char szSearchPath[260];
    memset(szSearchPath, 0, sizeof(szSearchPath));

    if (g_bDbgHelpLoaded)
        return true;
    if (g_bDbgHelpFailed)
        return false;

    g_hDbgHelp = BSLoadDbgHelp();
    if (!g_hDbgHelp)
    {
        StringCchCopyA(g_szBSDebugError, 4096, "cannot load dbghelp.dll");
        g_bDbgHelpFailed = true;
        return false;
    }

    if ((g_pfnMiniDumpWriteDump = (PFN_MINIDUMPWRITEDUMP)GetProcAddress(g_hDbgHelp, "MiniDumpWriteDump")) &&
        (g_pfnStackWalk = (PFN_STACKWALK)GetProcAddress(g_hDbgHelp, DBGHELP_NAME("StackWalk"))) &&
        (g_pfnSymFunctionTableAccess =
         (PFUNCTION_TABLE_ACCESS_ROUTINE)GetProcAddress(g_hDbgHelp,
                                                        DBGHELP_NAME("SymFunctionTableAccess"))) &&
        (g_pfnSymGetModuleBase =
         (PGET_MODULE_BASE_ROUTINE)GetProcAddress(g_hDbgHelp, DBGHELP_NAME("SymGetModuleBase"))) &&
        (g_pfnSymInitialize = (PFN_SYMINITIALIZE)GetProcAddress(g_hDbgHelp, "SymInitialize")) &&
        (g_pfnSymSetOptions = (PFN_SYMSETOPTIONS)GetProcAddress(g_hDbgHelp, "SymSetOptions")) &&
        (g_pfnSymGetOptions = (PFN_SYMGETOPTIONS)GetProcAddress(g_hDbgHelp, "SymGetOptions")) &&
        (g_pfnUnDecorateSymbolName = (PFN_UNDECORATESYMBOLNAME)GetProcAddress(g_hDbgHelp, "UnDecorateSymbolName")) &&
        (g_pfnSymGetLineFromAddr =
         (PFN_SYMGETLINEFROMADDR)GetProcAddress(g_hDbgHelp, DBGHELP_NAME("SymGetLineFromAddr"))) &&
        (g_pfnSymGetSymFromAddr =
         (PFN_SYMGETSYMFROMADDR)GetProcAddress(g_hDbgHelp, DBGHELP_NAME("SymGetSymFromAddr"))) &&
        (g_pfnSymGetModuleInfo =
         (PFN_SYMGETMODULEINFO)GetProcAddress(g_hDbgHelp, DBGHELP_NAME("SymGetModuleInfo"))))
    {
        g_pfnSymSetOptions((g_pfnSymGetOptions() & 0xFFFFFBE9) | 0x414);
        BuildSymbolSearchPath(szSearchPath);
        if (g_pfnSymInitialize(GetCurrentProcess(), szSearchPath, TRUE))
        {
            g_bDbgHelpLoaded = true;
            return true;
        }
    }

    StringCchCopyA(g_szBSDebugError, 4096, "cannot load dbghelp.dll : wrong version or SymInitialize fail");
    FreeLibrary(g_hDbgHelp);
    g_hDbgHelp = NULL;
    g_bDbgHelpFailed = true;
    return false;
}

// Writes <exe dir>\<exe name>_[YYYY-MM-DD hh-mm-ss]_N.dmp. Used as an exception filter.
LONG BSDebugWriteMiniDump(EXCEPTION_POINTERS* pExceptionInfo)
{
    char szModule[260];
    char szDrive[260];
    char szDir[260];
    char szName[260];
    char szSuffix[260];
    char szDumpFile[260];
    SYSTEMTIME st;

    if (!BSDebugLoadDbgHelp())
        return EXCEPTION_EXECUTE_HANDLER;

    GetModuleFileNameA(NULL, szModule, 260);
    _splitpath_s(szModule, szDrive, 260, szDir, 260, szName, 260, NULL, 0);
    GetLocalTime(&st);
    // A running number (1, 2, ...), as AgentServer 0x462240 does.
    static int s_nDumpCount = 0;
    if (StringCchPrintfA(szSuffix, 260, "_[%04d-%02d-%02d %02d-%02d-%02d]_%d", st.wYear, st.wMonth,
                         st.wDay, st.wHour, st.wMinute, st.wSecond, ++s_nDumpCount))
        return EXCEPTION_CONTINUE_SEARCH;
    if (StringCchCatA(szName, 260, szSuffix))
        return EXCEPTION_CONTINUE_SEARCH;
    _makepath_s(szDumpFile, 260, szDrive, szDir, szName, ".dmp");

#ifdef JMX_FRAMEWORK_2011
    // AgentServer 0x462240: the handle is checked, and a failed MiniDumpWriteDump is reported in
    // very_fatal_log.txt of the current directory. The invalid handle is still closed.
    HANDLE hFile = CreateFileA(szDumpFile, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile != INVALID_HANDLE_VALUE)
    {
        MINIDUMP_EXCEPTION_INFORMATION mei;
        mei.ThreadId = GetCurrentThreadId();
        mei.ExceptionPointers = pExceptionInfo;
        mei.ClientPointers = FALSE;
        if (!g_pfnMiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile,
                                    MiniDumpNormal, &mei, NULL, NULL))
        {
            LONG nError = (LONG)GetLastError();
            FILE* pFile = NULL;
            if (!fopen_s(&pFile, "very_fatal_log.txt", "a"))
            {
                SYSTEMTIME stLog;
                GetLocalTime(&stLog);
                if (nError > 0)
                    nError = (LONG)((nError & 0xFFFF) | 0x80070000);
                fprintf(pFile,
                        "[MiniDumpWriteDump] %04d-%02d-%02d %02d:%02d:%02d Cannot Write MiniDump "
                        "(LastError : %d)\r\n",
                        stLog.wYear, stLog.wMonth, stLog.wDay, stLog.wHour, stLog.wMinute,
                        stLog.wSecond, nError);
                fclose(pFile);
            }
        }
    }
    CloseHandle(hFile);
    return EXCEPTION_EXECUTE_HANDLER;
#else
    HANDLE hFile = CreateFileA(szDumpFile, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
    {
        StringCchPrintfA(g_szBSDebugError, 4096, "cannot create %s (LastError : %d)", szDumpFile,
                         GetLastError());
        return EXCEPTION_EXECUTE_HANDLER;
    }
    MINIDUMP_EXCEPTION_INFORMATION mei;
    mei.ThreadId = GetCurrentThreadId();
    mei.ExceptionPointers = pExceptionInfo;
    mei.ClientPointers = FALSE;
    g_pfnMiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, MiniDumpNormal, &mei,
                           NULL, NULL);
    CloseHandle(hFile);
    return EXCEPTION_EXECUTE_HANDLER;
#endif
}

// "\tmodule: file.cpp (line)\n\t\tsymbol\n\n". Returns the length written.
static int FormatStackFrame(char* pszOut, HANDLE hProcess, DWORD_PTR dwAddr)
{
    BYTE symBuf[sizeof(IMAGEHLP_SYMBOL) + 520];
    IMAGEHLP_SYMBOL* pSym = (IMAGEHLP_SYMBOL*)symBuf;
    IMAGEHLP_MODULE mod;
    IMAGEHLP_LINE line;
    DWORD_PTR dwDisp;
    DWORD dwLineDisp;
    char szFile[260];
    char szExt[260];
    char szUndecorated[260];

    memset(symBuf, 0, sizeof(symBuf));
    memset(&mod, 0, sizeof(mod));
    pSym->SizeOfStruct = 544;
    pSym->MaxNameLength = 520;
    mod.SizeOfStruct = sizeof(IMAGEHLP_MODULE);

    if (g_pfnSymGetModuleInfo(hProcess, dwAddr, &mod))
    {
        unsigned char* p = _mbsrchr((unsigned char*)mod.ImageName, '\\');
        StringCchPrintfA(pszOut, 520, "\t%s: ", p ? (char*)p + 1 : mod.ImageName);
    }
    else
    {
        StringCchPrintfA(pszOut, 520, "\t<unknown module>: ");
    }

    int nLen = lstrlenA(pszOut);
    if (g_pfnSymGetSymFromAddr(hProcess, dwAddr, &dwDisp, pSym))
    {
        line.Key = 0;
        line.LineNumber = 0;
        line.FileName = NULL;
        line.Address = 0;
        line.SizeOfStruct = sizeof(IMAGEHLP_LINE);
        if (g_pfnSymGetLineFromAddr(hProcess, dwAddr, &dwLineDisp, &line))
        {
            _splitpath_s(line.FileName, NULL, 0, NULL, 0, szFile, 260, szExt, 260);
            StringCchPrintfA(pszOut + nLen, 520 - nLen, "%s%s (%d)", szFile, szExt, line.LineNumber);
            nLen = lstrlenA(pszOut);
        }
        if (!g_pfnUnDecorateSymbolName(pSym->Name, szUndecorated, 260, 0x42E2))
            StringCchCopyA(szUndecorated, 260, pSym->Name);
        StringCchPrintfA(pszOut + nLen, 520 - nLen, "\n\t\t%s", szUndecorated);
    }
    else
    {
        StringCchPrintfA(pszOut + nLen, 520 - nLen, "<unknown symbol>");
    }

    nLen = lstrlenA(pszOut);
    StringCchPrintfA(pszOut + nLen, 520 - nLen, "\n\n");
    return lstrlenA(pszOut);
}

static void WalkStack(CONTEXT* pContext)
{
    char* pszOut = g_pszCallStack;
    HANDLE hProcess = GetCurrentProcess();
    HANDLE hThread = GetCurrentThread();
    char szFrame[520];

    if (!BSDebugLoadDbgHelp())
        return;

    typedef std::vector<DWORD_PTR, BSAlloc<DWORD_PTR>::Type> FrameVector;
    FrameVector frames;
    STACKFRAME sf;
    memset(&sf, 0, sizeof(sf));
#ifdef _WIN64
    // The stack walk unwinds this context as it goes.
    CONTEXT context = *pContext;
    const DWORD dwMachine = IMAGE_FILE_MACHINE_AMD64;
    sf.AddrPC.Offset = context.Rip;
    sf.AddrFrame.Offset = context.Rbp;
    sf.AddrStack.Offset = context.Rsp;
    void* pWalkContext = &context;
#else
    const DWORD dwMachine = IMAGE_FILE_MACHINE_I386;
    sf.AddrPC.Offset = pContext->Eip;
    sf.AddrFrame.Offset = pContext->Ebp;
    sf.AddrStack.Offset = pContext->Esp;
    void* pWalkContext = NULL;
#endif
    sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Mode = AddrModeFlat;

    for (unsigned i = 0; i < 64; ++i)
    {
        if (!g_pfnStackWalk(dwMachine, hProcess, hThread, &sf, pWalkContext, NULL,
                            g_pfnSymFunctionTableAccess, g_pfnSymGetModuleBase, NULL))
            break;
        if (i >= 3 && sf.AddrPC.Offset)
            frames.push_back(sf.AddrPC.Offset);
    }

    // The frames that fit whole into the 4096-byte buffer.
    unsigned nLeft = 4096 - 1;
    for (FrameVector::iterator it = frames.begin(); it != frames.end(); ++it)
    {
        unsigned n = FormatStackFrame(szFrame, hProcess, *it);
        if (nLeft < n)
            break;
        StringCchCatA(pszOut, 4096, szFrame);
        nLeft -= n;
    }
}

static LONG StackWalkFilter(EXCEPTION_POINTERS* pExceptionInfo)
{
    WalkStack(pExceptionInfo->ContextRecord);
    return EXCEPTION_EXECUTE_HANDLER;
}

// Not in the original: without a window the failed assertions go to the log, whatever the debug
// options of Server.cfg say about dialogs.

// An assertion without a text: its place in the module, for the PDB. Every place once only, some
// are hit for every object at a shutdown.
static void LogAssertPlace(void* pAddress)
{
    if (!BSDebugIsHeadless())
        return;
    static PVOID volatile s_apKnown[256];
    for (int i = 0; i < 256; ++i)
    {
        PVOID pOld = InterlockedCompareExchangePointer((PVOID*)&s_apKnown[i], pAddress, NULL);
        if (pOld == pAddress)
            return;
        if (!pOld)
            break;
    }
    char szModule[MAX_PATH];
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(pAddress, &mbi, sizeof(mbi))
        || !GetModuleFileNameA((HMODULE)mbi.AllocationBase, szModule, MAX_PATH))
    {
        return;
    }
    szModule[MAX_PATH - 1] = 0;
    const char* pszName = strrchr(szModule, '\\');
    char szText[MAX_PATH + 64];
    StringCchPrintfA(szText, sizeof(szText), "assertion failed at %s+0x%X (reported once)",
                     pszName ? pszName + 1 : szModule,
                     (unsigned)((char*)pAddress - (char*)mbi.AllocationBase));
    BSMessageBox(NULL, szText, "BSLib Debug Module", 0);
}

// The end of the process after an assertion that may not go on.
static void ExitAfterAssert(int nLine, const char* pszFile, const char* pszExpr, bool bLog)
{
    if (!BSDebugIsHeadless())
        ExitProcess(0);
    if (bLog)
    {
        char szText[0x600];
        StringCchPrintfA(szText, sizeof(szText), "Debug Assertion Failed: %s, line %d of %s",
                         pszExpr, nLine, pszFile);
        BSMessageBox(NULL, szText, "BSLib Debug Module", 0);
    }
    // Whoever started the server sees only this code (3 is that of abort()).
    ExitProcess(3);
}

#ifndef BS_NO_ASSERT_FAIL
BOOL BSAssertFail()
{
    BOOL noDebugger = !IsDebuggerPresent();
    if (g_dwBSDebugFlags[noDebugger] & BSDBG_MINIDUMP)
    {
        __try
        {
            throw "oops";
        }
        __except (BSDebugWriteMiniDump(GetExceptionInformation()))
        {
        }
    }
    // Not in the original: with a CrashReportURL the assert is reported (CrashReport.h; one
    // report per call site per 10 minutes, sent in the background). Nothing without it.
    CrashReport_ReportAssert(NULL, 0, NULL, _ReturnAddress(), false);
    LogAssertPlace(_ReturnAddress());
    return noDebugger;
}
#endif

void BSAssertFailAndThrow()
{
    BSAssertFail();
    throw 0;
}

static void __cdecl BSSETranslator(unsigned int uCode, EXCEPTION_POINTERS*)
{
    throw uCode;
}

void BSInstallSETranslator()
{
    // C4535: the translator only reaches code built with /EHa; installed as the original does.
#pragma warning(push)
#pragma warning(disable : 4535)
    _set_se_translator(BSSETranslator);
#pragma warning(pop)
    // The handler takes no arguments; the CRT's (cdecl) arguments are ignored.
    _set_invalid_parameter_handler((_invalid_parameter_handler)BSAssertFailAndThrow);
}

bool BSAssertDialog(int nLine, const char* pszFile, const char* pszFormat, ...)
{
    char szCallStack[4096];
    char szText[0x2400];
    char szExpr[1028];

    g_bBSDebugAsserted = TRUE;
    DWORD dwFlags = g_dwBSDebugFlags[!IsDebuggerPresent()];
    szCallStack[0] = 0;

    // A call stack and a minidump exclude each other (GatewayServer 0x475620, FarmManager
    // 0x4587e0, AgentServer 0x462b90).
    if (dwFlags & BSDBG_CALLSTACK)
    {
        __try
        {
            g_pszCallStack = szCallStack;
            throw "oops";
        }
        __except (StackWalkFilter(GetExceptionInformation()))
        {
        }
    }
    else if (dwFlags & BSDBG_MINIDUMP)
    {
        __try
        {
            g_pszCallStack = szCallStack;
            throw "oops";
        }
        __except (BSDebugWriteMiniDump(GetExceptionInformation()))
        {
        }
    }

    va_list args;
    va_start(args, pszFormat);
    // A longer text is cut (and terminated) at 0x3FF characters.
    _vsnprintf_s(szExpr, 0x400, _TRUNCATE, pszFormat, args);
    va_end(args);

    // Not in the original: with a CrashReportURL the assert is reported (CrashReport.h; one
    // report per file and line per 10 minutes). Waits for the upload (at most 10 s): the dialog
    // or the exit follows.
    CrashReport_ReportAssert(pszFile, nLine, szExpr, NULL, true);

    if (dwFlags & BSDBG_CALLBACK)
        g_pfnAssertCallback(nLine, pszFile, szExpr);

    DWORD dwContinue = dwFlags & BSDBG_DIALOG_CONTINUE;
    if (!dwContinue && !(dwFlags & BSDBG_DIALOG_EXIT))
        ExitAfterAssert(nLine, pszFile, szExpr, true);

    if (StringCchPrintfA(szText, sizeof(szText),
                         "Debug Assertion Failed.\n\nExpression : %s\nLine : %d\nFile : %s\n\n",
                         szExpr, nLine, pszFile))
        return false;

    if (dwFlags & BSDBG_CALLSTACK)
    {
        if (StringCchCatA(szText, sizeof(szText), "CallStack:\n"))
            return false;
        if (StringCchCatA(szText, sizeof(szText), szCallStack))
            return false;
        if (StringCchCatA(szText, sizeof(szText), "\n\n"))
            return false;
    }

    if (!dwContinue)
    {
        if (!BSDebugIsHeadless()
            && StringCchCatA(szText, sizeof(szText), "(press \"ok\" to exit program)"))
        {
            return false;
        }
        BSMessageBox(NULL, szText, "BSLib Debug Module", MB_ICONHAND);
        ExitAfterAssert(nLine, pszFile, NULL, false);
    }

    if (!BSDebugIsHeadless()
        && StringCchCatA(szText, sizeof(szText),
                         "(press \"ok\" to advance, press \"cancel\" to exit)"))
    {
        return false;
    }
    if (BSMessageBox(NULL, szText, "BSLib Debug Module", MB_OKCANCEL | MB_ICONHAND) != IDOK)
        ExitProcess(0);
    return (dwFlags & BSDBG_BREAK) == 0;
}

#ifdef JMX_FRAMEWORK_2011
// AgentServer 0x462d10: the message part of the assert dialogs, from the callback on (the same
// steps as the end of BSAssertDialog). The call stack is the buffer g_pszCallStack points to.
static bool BSAssertDialog_ShowMessage(const char* pszFile, const char* pszExpr, int nLine,
                                       DWORD dwFlags)
{
    char szText[0x2400];

    // Not in the original: as in BSAssertDialog.
    CrashReport_ReportAssert(pszFile, nLine, pszExpr, NULL, true);

    if (dwFlags & BSDBG_CALLBACK)
        g_pfnAssertCallback(nLine, pszFile, pszExpr);

    DWORD dwContinue = dwFlags & BSDBG_DIALOG_CONTINUE;
    if (!dwContinue && !(dwFlags & BSDBG_DIALOG_EXIT))
        ExitAfterAssert(nLine, pszFile, pszExpr, true);

    if (StringCchPrintfA(szText, sizeof(szText),
                         "Debug Assertion Failed.\n\nExpression : %s\nLine : %d\nFile : %s\n\n",
                         pszExpr, nLine, pszFile))
        return false;

    if (dwFlags & BSDBG_CALLSTACK)
    {
        if (StringCchCatA(szText, sizeof(szText), "CallStack:\n"))
            return false;
        if (StringCchCatA(szText, sizeof(szText), g_pszCallStack))
            return false;
        if (StringCchCatA(szText, sizeof(szText), "\n\n"))
            return false;
    }

    if (!dwContinue)
    {
        if (!BSDebugIsHeadless()
            && StringCchCatA(szText, sizeof(szText), "(press \"ok\" to exit program)"))
        {
            return false;
        }
        BSMessageBox(NULL, szText, "BSLib Debug Module", MB_ICONHAND);
        ExitAfterAssert(nLine, pszFile, NULL, false);
    }

    if (!BSDebugIsHeadless()
        && StringCchCatA(szText, sizeof(szText),
                         "(press \"ok\" to advance, press \"cancel\" to exit)"))
    {
        return false;
    }
    if (BSMessageBox(NULL, szText, "BSLib Debug Module", MB_OKCANCEL | MB_ICONHAND) != IDOK)
        ExitProcess(0);
    return (dwFlags & BSDBG_BREAK) == 0;
}

// AgentServer 0x462960 (not referenced in AgentServer).
bool BSAssertDialogW(int nLine, const wchar_t* pszFile, const wchar_t* pszFormat, ...)
{
    char szCallStack[4096];
    char szExpr[4096];
    wchar_t szExprW[0x400];
    char szFile[260];

    g_bBSDebugAsserted = TRUE;
    DWORD dwFlags = g_dwBSDebugFlags[!IsDebuggerPresent()];
    szCallStack[0] = 0;

    // As in BSAssertDialog, a call stack and a minidump exclude each other.
    if (dwFlags & BSDBG_CALLSTACK)
    {
        __try
        {
            g_pszCallStack = szCallStack;
            throw "oops";
        }
        __except (StackWalkFilter(GetExceptionInformation()))
        {
        }
    }
    else if (dwFlags & BSDBG_MINIDUMP)
    {
        __try
        {
            g_pszCallStack = szCallStack;
            throw "oops";
        }
        __except (BSDebugWriteMiniDump(GetExceptionInformation()))
        {
        }
    }

    va_list args;
    va_start(args, pszFormat);
    HRESULT hr = StringCchVPrintfW(szExprW, 0x400, pszFormat, args);
    va_end(args);
    if (hr != S_OK)
        return false;

    memset(szFile, 0, sizeof(szFile));
    memset(szExpr, 0, sizeof(szExpr));
    size_t cchFile = 0;
    size_t cchExpr = 0;
    if (!pszFile)
        return false;
    if (StringCchLengthW(pszFile, 4096, &cchFile) != S_OK)
        return false;
    if (StringCchLengthW(szExprW, 4096, &cchExpr) != S_OK)
        return false;
    if (!WideCharToMultiByte_wrap(pszFile, (int)cchFile, szFile, 260))
        return false;
    if (!WideCharToMultiByte_wrap(szExprW, (int)cchExpr, szExpr, 0x1000))
        return false;
    return BSAssertDialog_ShowMessage(szFile, szExpr, nLine, dwFlags);
}

// AgentServer 0x4619f0
void File_AppendString(const char* pszPath, const char* pszText)
{
    FILE* pFile = NULL;
    if (fopen_s(&pFile, pszPath, "a") == 0 && pFile)
    {
        fprintf_s(pFile, "%s", pszText);
        fclose(pFile);
    }
}
#endif

#ifdef OPENVSRO_NO_UI
static bool                     s_bHeadless = true;
#else
static bool                     s_bHeadless = false;
#endif
static PFN_BSHEADLESS_OUTPUT    s_pfnHeadlessOutput = NULL;

void BSDebugSetHeadless(PFN_BSHEADLESS_OUTPUT pfnOutput)
{
    s_pfnHeadlessOutput = pfnOutput;
    s_bHeadless = true;
}

bool BSDebugIsHeadless()
{
    return s_bHeadless;
}

int BSMessageBox(HWND hWnd, const char* pszText, const char* pszCaption, UINT uType)
{
#ifndef OPENVSRO_NO_UI
    if (!s_bHeadless)
        return MessageBoxA(hWnd, pszText, pszCaption, uType);
#else
    (void)hWnd;
#endif
    if (!pszText)
        pszText = "";
    if (!pszCaption)
        pszCaption = "Error";       // the caption MessageBoxA shows for NULL
    if (s_pfnHeadlessOutput)
        s_pfnHeadlessOutput(pszCaption, pszText);
    else
        fprintf(stderr, "[%s] %s\n", pszCaption, pszText);
    UINT uButtons = uType & MB_TYPEMASK;
    return uButtons == MB_YESNO || uButtons == MB_YESNOCANCEL ? IDYES : IDOK;
}

void BSDebugSetOutputCallback(PFN_BSDEBUG_OUTPUT pfn)
{
    g_pfnDebugOutput = pfn;
}

void BSDebugOutput(const char* pszFormat, ...)
{
    if (!g_pfnDebugOutput)
        return;

    char szText[1024];
    va_list args;
    va_start(args, pszFormat);
    StringCchVPrintfA(szText, 1024, pszFormat, args);
    va_end(args);
    StringCchCatA(szText, 1024, "\n");
    g_pfnDebugOutput(szText);
}

int BSMessageBoxPrintf(const char* pszFormat, ...)
{
    int nResult = lstrlenA(pszFormat);
    if (nResult >= 1024)
        return nResult;

    char szText[1024];
    memset(szText, 0, sizeof(szText));
    va_list args;
    va_start(args, pszFormat);
    StringCchVPrintfA(szText, 1024, pszFormat, args);
    va_end(args);
    return BSMessageBox(NULL, szText, "BSObj Plugin", 0);
}
