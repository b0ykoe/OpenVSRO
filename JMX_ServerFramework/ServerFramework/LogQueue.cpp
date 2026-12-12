#include "LogQueue.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/thread/ThreadManager.h"
#include "BSNet/Msg.h"
#include "Common/Framework/MassiveMsg.h"
#include "ServerFramework/ServerApp.h"
#include "ServerFramework/ServerConfig.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerFramework/ServerFramework.h"
#include "ServerFramework/ServerUiExtern.h"

#include <strsafe.h>

using namespace ServerFramework;

// Level names by the high byte of the log flags (0x4F81C8); higher levels give "".
static const char* const s_apszLogLevel[4] = { "notify", "warnning", "fatal", "unknown" };
const char* LogLevel_ToString(DWORD dwFlags)
{
    BYTE byLevel = HIBYTE(HIWORD(dwFlags));
#ifdef JMX_FRAMEWORK_2007
    // FarmManager 0x409220: higher levels are "unknown".
    if (byLevel > 3)
        byLevel = 3;
    return s_apszLogLevel[byLevel];
#else
    if (byLevel <= 3)
        return s_apszLogLevel[byLevel];
    return "";
#endif
}

#ifdef JMX_FRAMEWORK_2007
// FarmManager 0x40a630: a 0x2800-byte buffer.
#define LOG_PRINTF_BUFFER_SIZE 0x2800
#else
#define LOG_PRINTF_BUFFER_SIZE 0x2000
#endif

int LogPrintf(DWORD dwFlags, const char* pszFormat, ...)
{
    char szText[LOG_PRINTF_BUFFER_SIZE];
    va_list args;
    va_start(args, pszFormat);
    int n = _vsnprintf_s(szText, sizeof(szText), sizeof(szText) - 1, pszFormat, args);
    va_end(args);
    if (n < 0 || n > (int)sizeof(szText) - 1)
    {
        szText[sizeof(szText) - 1] = 0;
        BSAssertFail();
        return FALSE;
    }
    if (n == sizeof(szText) - 1)
        szText[sizeof(szText) - 1] = 0;

    if (g_pBSNet && (g_hServerFrameWnd || g_hServerIOCP))
    {
        CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
        pMsg->SetOpcode(SERVER_CONTROL_LOG);
        pMsg->WriteBytes(&dwFlags, 4);
        *pMsg << szText;
        LogQueue_PostToIOCP(pMsg);
    }
    else
    {
        BS_THREAD_TRACE(LogLevel_ToString(dwFlags));
    }
    return TRUE;
}

HMODULE LoadServerDll(const char* pszDll)
{
    HMODULE hModule = LoadLibraryA(pszDll);
    if (hModule)
        return hModule;
    DWORD dwError = GetLastError();
    if (dwError == ERROR_BAD_EXE_FORMAT)
    {
#ifdef _WIN64
        LogPrintf(0x2000000,
                  "%s cannot be loaded: it is not a 64-bit DLL and this is the x64 build "
                  "of the server. Use a 64-bit version of the DLL or the x86 build of this server.",
                  pszDll);
#else
        LogPrintf(0x2000000,
                  "%s cannot be loaded: it is not a 32-bit DLL and this is the x86 build "
                  "of the server.", pszDll);
#endif
    }
    else if (dwError == ERROR_MOD_NOT_FOUND)
    {
        LogPrintf(0x2000000, "%s cannot be loaded: the file, or a DLL it needs, is missing.",
                  pszDll);
    }
    else
    {
        LogPrintf(0x2000000, "%s cannot be loaded: error %u", pszDll, dwError);
    }
    SetLastError(dwError);
    return NULL;
}

void LogQueue_PostToIOCP(CMsg* pMsg)
{
    if (!PostQueuedCompletionStatus(g_hServerIOCP, 4, 1, &pMsg->m_Overlapped))
        g_pBSNet->ReleaseMsg(pMsg);
}

void __cdecl CServerApp::LogMsgPoolEntry(DWORD dwOpcode, DWORD dwCount)
{
#ifdef JMX_FRAMEWORK_2011
    // Upper-case hex in the 2011 framework (Agent, Global, SM, GS 0x935720).
    LogPrintf(0x2000001, "[MsgID: 0x%X >> Count: %d]", dwOpcode, dwCount);
#else
    LogPrintf(0x2000001, "[MsgID: 0x%x >> Count: %d]", dwOpcode, dwCount);
#endif
}

void CServerApp::WriteStartupErrorFile(const char* pszModule, const char* pszFormat, ...)
{
    char szText[MAX_PATH];
    va_list args;
    va_start(args, pszFormat);
    int n = _vsnprintf_s(szText, MAX_PATH, MAX_PATH - 1, pszFormat, args);
    va_end(args);
    if (n < 0 || n > MAX_PATH - 1)
    {
        szText[MAX_PATH - 1] = 0;
        BSAssertFail();
    }
    else if (n == MAX_PATH - 1)
    {
        szText[MAX_PATH - 1] = 0;
    }

    char szFile[MAX_PATH];
    if (StringCchPrintfA(szFile, MAX_PATH, "%s\\StartupError_%s.txt",
                         g_ServerGlobals.szModuleDir, pszModule))
    {
        BSAssertFail();
    }
    FILE* pFile;
    if (!fopen_s(&pFile, szFile, "a"))
    {
        fprintf(pFile, "%s\n", szText);
        fclose(pFile);
    }
}

FILE* ReportLog_Create(char* pszFile)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    if (StringCchPrintfA(pszFile, MAX_PATH, "%s\\ReportLog_[%s][%04d-%02d-%02d %02d-%02d-%02d].txt",
                         g_ServerGlobals.szModuleDir, g_ServerGlobals.szServiceName, st.wYear,
                         st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond))
    {
        BSAssertFail();
    }
    FILE* pFile;
    if (fopen_s(&pFile, pszFile, "w"))
    {
        BSAssertFail();
        return NULL;
    }
    return pFile;
}

void FatalLog_AppendLine(const char* pszText)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    char szFile[MAX_PATH];
    if (StringCchPrintfA(szFile, MAX_PATH, "%s\\%04d-%02d-%02d_FatalLog.txt",
                         g_ServerGlobals.szModuleDir, st.wYear, st.wMonth, st.wDay))
    {
        BSAssertFail();
    }
    FILE* pFile;
    if (!fopen_s(&pFile, szFile, "a"))
    {
#ifdef JMX_FRAMEWORK_2011
        // AgentServer 0x430570: the module name in brackets before the text.
        fprintf(pFile, "%04d-%02d-%02d\t%02d:%02d:%02d\t[%s]\t%s\n", st.wYear, st.wMonth,
                st.wDay, st.wHour, st.wMinute, st.wSecond, g_ServerGlobals.szServiceName,
                pszText);
#else
        fprintf(pFile, "%04d-%02d-%02d\t%02d:%02d:%02d\t%s\n", st.wYear, st.wMonth, st.wDay,
                st.wHour, st.wMinute, st.wSecond, pszText);
#endif
        fclose(pFile);
    }
}

#ifdef JMX_FRAMEWORK_2011
// AgentServer 0x42b800
bool LogFile_AppendTimestampedLine(const char* pszPath, const char* pszFormat, ...)
{
    if (!pszPath || !pszFormat)
        return false;
    char szText[0x1000];
    va_list args;
    va_start(args, pszFormat);
    int n = _vsnprintf_s(szText, sizeof(szText), sizeof(szText) - 1, pszFormat, args);
    va_end(args);
    if (n < 0 || n > (int)sizeof(szText) - 1)
        return false;
    if (n == sizeof(szText) - 1)
        szText[sizeof(szText) - 1] = 0;

    char szFile[MAX_PATH];
    if (StringCchPrintfA(szFile, MAX_PATH, "%s", pszPath))
        return false;
    SYSTEMTIME st;
    GetLocalTime(&st);
    char szLine[0x2000];
    if (StringCchPrintfA(szLine, sizeof(szLine), "%04d-%02d-%02d\t%02d:%02d:%02d\t%s\r\n",
                         st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, szText))
    {
        return false;
    }
    File_AppendString(szFile, szLine);
    return true;
}
#endif
