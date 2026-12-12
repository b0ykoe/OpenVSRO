#pragma once

#include <windows.h>

// BSLib debug module: assert handling, stack traces and minidumps through dbghelp.dll.
//
// Behaviour is driven by a flag word chosen with IsDebuggerPresent(): index 0 with a debugger
// attached, 1 without. Release defaults of the original binaries are 0x112 and 0x12A.
enum
{
    BSDBG_DIALOG_CONTINUE   = 0x002,    // assert dialog offers OK (continue) / Cancel (exit)
    BSDBG_DIALOG_EXIT       = 0x004,    // assert dialog offers OK (exit)
    BSDBG_CALLSTACK         = 0x008,    // add a call stack to the assert dialog
    BSDBG_BREAK             = 0x010,    // assert dialog tells the caller to break into the debugger
    BSDBG_MINIDUMP          = 0x200,    // asserts write a minidump next to the exe
    BSDBG_CALLBACK          = 0x400,    // asserts are passed to the registered callback
};

typedef void (*PFN_BSASSERT_CALLBACK)(int nLine, const char* pszFile, const char* pszExpr);

extern DWORD g_dwBSDebugFlags[2];
extern BOOL  g_bBSDebugAsserted;            // set once any assert dialog ran
extern char  g_szBSDebugError[4096];        // why dbghelp.dll could not be used

void BSDebugSetFlags(DWORD dwWithDebugger, DWORD dwWithoutDebugger);
void BSDebugSetAssertCallback(PFN_BSASSERT_CALLBACK pfn);

// Receiver of BSDebugOutput (SetGlobal_4F9D10).
typedef void (*PFN_BSDEBUG_OUTPUT)(const char* pszText);
void BSDebugSetOutputCallback(PFN_BSDEBUG_OUTPUT pfn);

// DebugOutputf: formats into 1024 bytes, appends a newline and passes the text to the output
// callback. Nothing without a callback.
void BSDebugOutput(const char* pszFormat, ...);

// MsgBoxPrintf: message box "BSObj Plugin" with the formatted text (1024 bytes). Format strings
// of 1024 characters or more show nothing (the result is then lstrlenA of the format).
int BSMessageBoxPrintf(const char* pszFormat, ...);

// Not in the originals: a server without a window (Server.cfg ServerUI "console", -console, a
// NO_UI build) has nobody who could answer a message box. Every box of the servers and of the
// libraries they use goes through BSMessageBox. Headless it shows nothing: the text goes to the
// receiver (stderr without one) and the answer is OK (Yes for a Yes / No box), so the caller goes
// on. An assert dialog (BSAssertDialog) continues, or exits where its only button exits.
typedef void (*PFN_BSHEADLESS_OUTPUT)(const char* pszCaption, const char* pszText);
void BSDebugSetHeadless(PFN_BSHEADLESS_OUTPUT pfnOutput);
bool BSDebugIsHeadless();
int BSMessageBox(HWND hWnd, const char* pszText, const char* pszCaption, UINT uType);

// BS_NO_ASSERT_FAIL: the 2007 client build (silkroad.exe launcher) has no BSAssertFail. Every
// BS_ASSERT and every direct BSAssertFail call of the framework leaves no code there (FarmManager,
// built on the same 2007 framework, calls BSAssertFail 0x458bc0 at the same places, e.g. the
// CSingleLockBS check, CMsg reads, CMassiveMsg::SetRecvHeader, the massive message pool's
// Free(NULL)). The assert dialog (BS_ASSERT_DIALOG, BSAssertDialog 0x411480) is still compiled
// in. The empty function the launcher calls in CChunkAllocatorMT<T>::Free(NULL) (0x40e820) is
// not an assertion: the servers call their empty stub there too (GatewayServer 0x474790,
// FarmManager 0x457970), and it has no effect.
#ifdef BS_NO_ASSERT_FAIL
inline BOOL BSAssertFail()
{
    return TRUE;
}
#else
// Release-build invariant check. Writes a minidump when BSDBG_MINIDUMP is set, otherwise does
// nothing. Never throws.
BOOL BSAssertFail();
#endif

// BSAssertFail followed by throw (int)0.
__declspec(noreturn) void BSAssertFailAndThrow();

// GatewayServer_RunWithSETranslator (GatewayServer 0x475af0): on the calling thread structured
// exceptions are thrown as unsigned int (the exception code), invalid CRT parameters assert and
// throw. Called by the modules' RegisterMainProcessTask.
void BSInstallSETranslator();

// Assert dialog. With BSDBG_CALLSTACK the call stack is collected and no minidump is written;
// otherwise BSDBG_MINIDUMP writes one. Returns FALSE when the caller should break into the
// debugger.
bool BSAssertDialog(int nLine, const char* pszFile, const char* pszFormat, ...);

// LoadLibrary of dbghelp.dll; an x64 build takes that of Windows when the one next to the exe is
// 32-bit.
HMODULE BSLoadDbgHelp();
bool BSDebugLoadDbgHelp();
LONG BSDebugWriteMiniDump(EXCEPTION_POINTERS* pExceptionInfo);

#ifdef _DBGHELP_
// dbghelp.dll's MiniDumpWriteDump as BSDebugLoadDbgHelp resolved it (NULL before a successful load). The
// game client's crash filter (sro_client 0x832110) writes its own dump through it (0x0111A04C there).
// Declared only for files that include <dbghelp.h> first.
typedef BOOL (WINAPI* PFN_MINIDUMPWRITEDUMP)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
                                             PMINIDUMP_EXCEPTION_INFORMATION,
                                             PMINIDUMP_USER_STREAM_INFORMATION,
                                             PMINIDUMP_CALLBACK_INFORMATION);
extern PFN_MINIDUMPWRITEDUMP g_pfnMiniDumpWriteDump;
#endif

// The January 2011 framework (GlobalManager) is the July 2011 one plus a few blocks.
#if defined(JMX_FRAMEWORK_2011_01) && !defined(JMX_FRAMEWORK_2011)
#error JMX_FRAMEWORK_2011_01 needs JMX_FRAMEWORK_2011 (see GLOBAL_DEFS in the Makefile)
#endif

// The August 2011 framework (SR_ShardManager) is the July 2011 one with the January 2011 DB layer
// plus a few blocks.
#if defined(JMX_FRAMEWORK_2011_08) \
    && (!defined(JMX_FRAMEWORK_2011) || !defined(JMX_FRAMEWORK_2011_01))
#error JMX_FRAMEWORK_2011_08 needs JMX_FRAMEWORK_2011 and JMX_FRAMEWORK_2011_01 (see SHARD_DEFS)
#endif

#ifdef JMX_FRAMEWORK_2011
// Wide character assert dialog (AgentServer 0x462960): the file name and the formatted text
// (0x400 characters) are converted to the ANSI code page; with BSDBG_CALLSTACK no minidump is
// written. Returns FALSE when the caller should break into the debugger.
bool BSAssertDialogW(int nLine, const wchar_t* pszFile, const wchar_t* pszFormat, ...);

// File_AppendString (AgentServer 0x4619f0): appends the text to the file (fopen_s "a").
void File_AppendString(const char* pszPath, const char* pszText);
#endif

#ifdef BS_NO_ASSERT_FAIL
#define BS_ASSERT(expr) ((void)0)
#else
#define BS_ASSERT(expr) ((expr) ? (void)0 : (void)BSAssertFail())
#endif

#define BS_ASSERT_DIALOG(expr)                                              \
    do                                                                      \
    {                                                                       \
        if (!(expr) && !BSAssertDialog(__LINE__, __FILE__, #expr))          \
            __debugbreak();                                                 \
    } while (0)

// Deliberate access violation the original code uses for hard bounds failures.
#define BS_CRASH() (*(volatile int*)0 = 2000)
