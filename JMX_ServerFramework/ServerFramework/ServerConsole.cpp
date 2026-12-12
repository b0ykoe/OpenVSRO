#include "ServerConsole.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <list>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/thread/SynchObject.h"
#include "ServerFramework/LogQueue.h"
#include "ServerFramework/MonitorGraph.h"
#include "ServerFramework/ServerApp.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerConfig.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerFramework/ServerFramework.h"

#include <strsafe.h>

using namespace ServerFramework;

#ifndef ENABLE_EXTENDED_FLAGS           // the SDK of VC++ 2005 has it only for _WIN32_WINNT 0x0600
#define ENABLE_EXTENDED_FLAGS 0x0080
#endif

// LogLevel_ToString (0x443e20, LogQueue.cpp): name of the level in the high byte of the flags.
const char* LogLevel_ToString(DWORD dwFlags);

namespace
{

// Lines the "log save" command writes: more than the window's 500, nobody scrolls here.
enum { MAX_HISTORY = 5000 };

CCriticalSectionBS      s_csOutput;             // the output and the history
std::list<std::string>  s_listHistory;          // "level\ttext\ttime" as in the saved log
size_t                  s_nHistory = 0;         // std::list::size
HANDLE                  s_hOutput = NULL;
bool                    s_bConsoleOutput = false;   // s_hOutput is a console (colours)
bool                    s_bConsoleInput = false;
HANDLE                  s_hInput = NULL;
HANDLE                  s_hStopped = NULL;      // set when the server has stopped
DWORD                   s_dwStartTick = 0;
bool                    s_bQuitWarned = false;  // PromptAtClose

// Console colours of the log levels (s_awConsoleColor of LogQueue.cpp in the originals).
WORD LevelColor(DWORD dwFlags)
{
    static const WORD s_awColor[4] = { 0x7, 0xE, 0xC, 0xF };
    DWORD dwLevel = dwFlags >> 24;
    return s_awColor[dwLevel < 4 ? dwLevel : 3];
}

void WriteRaw(const char* pszText, size_t nLength)
{
    DWORD dwWritten;
    while (nLength)
    {
        DWORD dwPart = nLength > 0x4000 ? 0x4000 : (DWORD)nLength;
        if (!WriteFile(s_hOutput, pszText, dwPart, &dwWritten, NULL) || !dwWritten)
            return;
        pszText += dwWritten;
        nLength -= dwWritten;
    }
}

bool IsFileOrPipe(HANDLE hFile)
{
    if (!hFile || hFile == INVALID_HANDLE_VALUE)
        return false;
    DWORD dwType = GetFileType(hFile);
    return dwType == FILE_TYPE_DISK || dwType == FILE_TYPE_PIPE;
}

// Answer of a command: not a log line.
void Print(const char* pszFormat, ...)
{
    char szText[2048];
    va_list args;
    va_start(args, pszFormat);
    StringCchVPrintfA(szText, sizeof(szText), pszFormat, args);
    va_end(args);
    CSingleLockBS lock(&s_csOutput, TRUE);
    if (s_bConsoleOutput)
        SetConsoleTextAttribute(s_hOutput, 0xF);
    WriteRaw(szText, strlen(szText));
    WriteRaw("\r\n", 2);
    if (s_bConsoleOutput)
        SetConsoleTextAttribute(s_hOutput, 0x7);
}

// A message box or assert dialog of a server without a window (BSMessageBox): a fatal line, at
// once and also in the fatal log file. It may come from any thread, before the engine exists and
// right before ExitProcess, so it does not go through LogPrintf.
void LogMessageBox(const char* pszCaption, const char* pszText)
{
    std::string strLine("[");
    strLine.append(pszCaption);
    strLine.append("] ");
    for (const char* p = pszText; *p; ++p)
    {
        if (*p != '\n')
            strLine.append(1, *p);
        else if (p[1] && p[1] != '\n')
            strLine.append(" | ");
    }
    Console_WriteLogLine(0x2000001, strLine.c_str());
    if (g_ServerGlobals.szModuleDir[0])
        FatalLog_AppendLine(strLine.c_str());
}

BOOL WINAPI ConsoleCtrlHandler(DWORD dwCtrlType)
{
    Console_WriteLogLine(0, "stop requested");
    CServerApp::PostQuit();
    // After a close, logoff or shutdown event Windows ends the process when the handler returns
    // (or after its own timeout): wait for the orderly end. Ctrl+C and Ctrl+Break just go on.
    if (dwCtrlType != CTRL_C_EVENT && dwCtrlType != CTRL_BREAK_EVENT && s_hStopped)
        WaitForSingleObject(s_hStopped, INFINITE);
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// Input

void PostCommand(const std::string& strLine)
{
    size_t nBegin = strLine.find_first_not_of(" \t\r\n");
    if (nBegin == std::string::npos)
        return;
    size_t nEnd = strLine.find_last_not_of(" \t\r\n");
    char* pszCommand = new char[nEnd - nBegin + 2];
    memcpy(pszCommand, strLine.c_str() + nBegin, nEnd - nBegin + 1);
    pszCommand[nEnd - nBegin + 1] = 0;
    if (!PostQueuedCompletionStatus(g_hServerIOCP, 1, SERVER_CONSOLE_COMMAND_KEY,
                                    (LPOVERLAPPED)pszCommand))
    {
        delete[] pszCommand;
    }
}

// Reads lines until the input ends (which does not stop the server). Ends with the process.
DWORD WINAPI InputThreadProc(LPVOID)
{
    std::string strLine;
    char szPart[512];
    DWORD dwRead;
    while (ReadFile(s_hInput, szPart, sizeof(szPart), &dwRead, NULL))
    {
        // Ctrl+C in a console ends the read with nothing read; a file or pipe is at its end.
        if (!dwRead)
        {
            if (s_bConsoleInput)
                continue;
            break;
        }
        for (DWORD i = 0; i < dwRead; ++i)
        {
            if (szPart[i] != '\n')
            {
                if (strLine.size() < 1024)
                    strLine.append(1, szPart[i]);
                continue;
            }
            PostCommand(strLine);
            strLine.erase();
        }
    }
    PostCommand(strLine);
    return 0;
}

// ---------------------------------------------------------------------------------------------
// Commands

const char* StateName(int nState)
{
    switch (nState)
    {
    case 0: return "offline";
    case 1: return "started";
    case SERVER_STATE_INITIALIZING: return "initializing";
    case SERVER_STATE_CERTIFYING: return "certifying";
    case 4: return "ready, not in service";
    case 5: return "in service";
    case 7: return "stopping";
    case SERVER_STATE_STOPPED: return "stopped";
    }
    return "?";
}

void PrintCounter(const char* pszName, float fValue)
{
    Print("  %-28s %.0f", pszName, fValue);
}

// The monitor view.
void OnStatus()
{
    DWORD dwSeconds = (GetTickCount() - s_dwStartTick) / 1000;
    Print("%s, process %u, up %u:%02u:%02u", g_ServerGlobals.szServiceName, GetCurrentProcessId(),
          dwSeconds / 3600, dwSeconds / 60 % 60, dwSeconds % 60);
    if (g_pSelfBody)
    {
        Print("body %u, port %u, state %d (%s)", g_pSelfBody->wID, g_pSelfBody->wPort,
              g_pSelfBody->nState, StateName(g_pSelfBody->nState));
    }
    else
    {
        Print("not certified yet");
    }
    MonitorGraph_EnumCounters(PrintCounter);
}

// The architecture view.
void OnServers()
{
    if (!g_pServerBodyList || !g_pServerCordList)
    {
        Print("not certified yet");
        return;
    }
    Print("servers:");
    for (ServerBodyList::iterator it = g_pServerBodyList->begin(); it != g_pServerBodyList->end();
         ++it)
    {
        SERVER_BODY* pBody = *it;
        Print("  %5u  %-20s %-16s port %-5u  %s%s", pBody->wID,
              pBody->pModule ? pBody->pModule->szName : "?",
              pBody->pMachine ? pBody->pMachine->szPublicIP : "?", pBody->wPort,
              StateName(pBody->nState), pBody == g_pSelfBody ? "  (this one)" : "");
    }
    Print("links:");
    for (ServerCordList::iterator it = g_pServerCordList->begin(); it != g_pServerCordList->end();
         ++it)
    {
        SERVER_CORD* pCord = *it;
        bool bSelf = g_pSelfBody
                     && (pCord->wFromID == g_pSelfBody->wID || pCord->wToID == g_pSelfBody->wID);
        if (!bSelf)
            continue;
        Print("  %5u -> %-5u  %s", pCord->wFromID, pCord->wToID,
              pCord->dwSessionID ? "connected" : "not connected");
    }
}

void OnDump(const char* pszWhat)
{
    if (!*pszWhat || !lstrcmpiA(pszWhat, "all"))
        ServerDump_Write(SERVER_DUMP_ENGINE_VERSION | SERVER_DUMP_MSG_USAGE | SERVER_DUMP_CUSTOM);
    else if (!lstrcmpiA(pszWhat, "version"))
        ServerDump_Write(SERVER_DUMP_ENGINE_VERSION);
    else if (!lstrcmpiA(pszWhat, "msg"))
        ServerDump_Write(SERVER_DUMP_MSG_USAGE);
    else if (!lstrcmpiA(pszWhat, "custom"))
        ServerDump_Write(SERVER_DUMP_CUSTOM);
    else
        Print("dump version | msg | custom | all");
}

void SaveLog()
{
    char szFile[MAX_PATH];
    FILE* pFile = ReportLog_Create(szFile);
    if (!pFile)
        return;
    {
        CSingleLockBS lock(&s_csOutput, TRUE);
        for (std::list<std::string>::iterator it = s_listHistory.begin();
             it != s_listHistory.end(); ++it)
        {
            fprintf(pFile, "%s\n", it->c_str());
        }
    }
    fclose(pFile);
    LogPrintf(0, "successfully log saved : %s", szFile);
}

void ClearLog()
{
    CSingleLockBS lock(&s_csOutput, TRUE);
    s_listHistory.clear();
    s_nHistory = 0;
}

void OnLog(const char* pszWhat)
{
    if (!lstrcmpiA(pszWhat, "save"))
    {
        SaveLog();
    }
    else if (!lstrcmpiA(pszWhat, "clear"))
    {
        ClearLog();
        Print("log cleared");
    }
    else if (!lstrcmpiA(pszWhat, "saveclear"))
    {
        SaveLog();
        ClearLog();
    }
    else
    {
        Print("log save | clear | saveclear");
    }
}

#ifdef JMX_FRAMEWORK_2011
void OnSuspected(const char* pszWhat)
{
    if (!lstrcmpiA(pszWhat, "register"))
        g_pServerApp->OnSuspectedUserCommand(0, 0);
    else if (!lstrcmpiA(pszWhat, "unregister"))
        g_pServerApp->OnSuspectedUserCommand(0, 1);
    else if (!lstrcmpiA(pszWhat, "show"))
        g_pServerApp->OnSuspectedUserCommand(0, 2);
    else
        Print("suspected register | unregister | show");
}
#endif

void OnQuit()
{
    // PromptAtClose: the window asks before it closes a server in service.
    if (g_ServerGlobals.bPromptAtClose && g_pSelfBody && g_pSelfBody->nState == 5
        && !s_bQuitWarned)
    {
        s_bQuitWarned = true;
        Print("server is operating: type quit again to stop it");
        return;
    }
    CServerApp::PostQuit();
}

void OnHelp()
{
    Print("status                                  state and counters");
    Print("servers                                 the servers of the farm and the links of this one");
    Print("dump [version | msg | custom | all]     diagnostic dump");
    Print("log save | clear | saveclear            the log lines since the start (at most %d)",
          MAX_HISTORY);
#ifdef JMX_FRAMEWORK_2011
    Print("suspected register | unregister | show  suspected users (SR_ShardManager)");
    Print("reload                                  quest scripts (SR_GameServer)");
#endif
    Print("quit                                    stops the server (as Ctrl+C)");
}

} // namespace

// ---------------------------------------------------------------------------------------------

SERVER_UI ServerUI_FromName(const char* pszName)
{
    if (!lstrcmpiA(pszName, "window"))
        return SERVER_UI_WINDOW;
    if (!lstrcmpiA(pszName, "console"))
        return SERVER_UI_CONSOLE;
    return SERVER_UI_DEFAULT;
}

SERVER_UI ServerUI_FromCommandLine(const char* pszCmdLine)
{
    SERVER_UI nResult = SERVER_UI_DEFAULT;
    std::string strLine(pszCmdLine ? pszCmdLine : "");
    size_t nPos = 0;
    while ((nPos = strLine.find_first_not_of(" \t", nPos)) != std::string::npos)
    {
        size_t nEnd = strLine.find_first_of(" \t", nPos);
        if (nEnd == std::string::npos)
            nEnd = strLine.size();
        size_t nName = strLine.find_first_not_of("-/", nPos);
        if (nName != std::string::npos && nName > nPos && nName < nEnd)
        {
            SERVER_UI nUI = ServerUI_FromName(strLine.substr(nName, nEnd - nName).c_str());
            if (nUI != SERVER_UI_DEFAULT)
                nResult = nUI;
        }
        nPos = nEnd;
    }
    return nResult;
}

int __cdecl Console_WriteLogLine(DWORD dwFlags, const char* pszText)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    char szTime[32];
    StringCchPrintfA(szTime, sizeof(szTime), "%04d-%02d-%02d %02d:%02d:%02d %03d", st.wYear,
                     st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    const char* pszLevel = LogLevel_ToString(dwFlags);

    std::string strLine(szTime);
    strLine.append(" [");
    strLine.append(pszLevel);
    strLine.append("] ");
    strLine.append(pszText);
    strLine.append("\r\n");
    std::string strHistory(pszLevel);
    strHistory.append(1, '\t');
    strHistory.append(pszText);
    strHistory.append(1, '\t');
    strHistory.append(szTime);

    CSingleLockBS lock(&s_csOutput, TRUE);
    s_listHistory.push_back(strHistory);
    if (++s_nHistory > MAX_HISTORY)
    {
        s_listHistory.pop_front();
        --s_nHistory;
    }
    if (!s_hOutput)
        return 0;
    if (s_bConsoleOutput)
        SetConsoleTextAttribute(s_hOutput, LevelColor(dwFlags));
    WriteRaw(strLine.c_str(), strLine.size());
    if (s_bConsoleOutput)
        SetConsoleTextAttribute(s_hOutput, 0x7);
    return 0;
}

bool ServerConsole_Open()
{
    s_dwStartTick = GetTickCount();

    // Nothing may wait for somebody at the screen: the boxes of the servers, of the C runtime
    // (abort, pure virtual call) and of Windows (missing disk, crash).
    BSDebugSetHeadless(LogMessageBox);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    // For GFXFileManager.dll, which has no other way to know (GFXFileManager.cpp there).
    SetEnvironmentVariableA("OPENVSRO_HEADLESS", "1");

    HANDLE hOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE hInput = GetStdHandle(STD_INPUT_HANDLE);
    bool bOutputRedirected = IsFileOrPipe(hOutput);
    bool bInputRedirected = IsFileOrPipe(hInput);
    bool bOwnConsole = false;
    if (!bOutputRedirected)
    {
        // A console program (NO_UI build) has a console already, a window program none.
        bOwnConsole = AllocConsole() != FALSE;
        hOutput = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (hOutput == INVALID_HANDLE_VALUE)
            return false;
    }
    if (!bInputRedirected)
    {
        hInput = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (hInput == INVALID_HANDLE_VALUE)
            hInput = NULL;
    }

    s_hStopped = CreateEventA(NULL, TRUE, FALSE, NULL);
    s_bConsoleInput = hInput && !bInputRedirected;
    s_hInput = hInput;
    {
        CSingleLockBS lock(&s_csOutput, TRUE);
        s_bConsoleOutput = !bOutputRedirected;
        s_hOutput = hOutput;
        g_hServerConsole = hOutput;
    }
    SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);
    // "Ignore Ctrl+C" is inherited from the parent (a service wrapper, start /b): off again.
    SetConsoleCtrlHandler(NULL, FALSE);
    if (!bOutputRedirected)
    {
        SetConsoleTitleA(g_ServerGlobals.szServiceName);
        // The texts are in the ANSI code page, as in the window's log.
        SetConsoleOutputCP(GetACP());
    }
    if (s_bConsoleInput)
    {
        // No quick edit: a click into the console would stop every write to it, and with it the
        // loop of the server. Marking text still works from the console's menu.
        SetConsoleMode(hInput, ENABLE_EXTENDED_FLAGS | ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT
                               | ENABLE_ECHO_INPUT);
    }
#ifndef OPENVSRO_NO_UI
    // Windows gives a console program a few seconds after a click on the close button; some
    // servers need longer to save everything. Ctrl+C and "quit" have no such limit.
    if (bOwnConsole)
    {
        HMENU hMenu = GetSystemMenu(GetConsoleWindow(), FALSE);
        if (hMenu)
            DeleteMenu(hMenu, SC_CLOSE, MF_BYCOMMAND);
    }
#else
    (void)bOwnConsole;
#endif
    return true;
}

void ServerConsole_StartInput()
{
    if (!s_hInput)
        return;
    DWORD dwThreadID;
    HANDLE hThread = CreateThread(NULL, 0, InputThreadProc, NULL, 0, &dwThreadID);
    if (hThread)
        CloseHandle(hThread);
}

void ServerConsole_OnCommand(LPOVERLAPPED pCommand)
{
    char* pszCommand = (char*)pCommand;
    std::string strCommand(pszCommand);
    delete[] pszCommand;

    std::string strArg;
    size_t nEnd = strCommand.find_first_of(" \t");
    if (nEnd != std::string::npos)
    {
        size_t nArg = strCommand.find_first_not_of(" \t", nEnd);
        strArg = strCommand.substr(nArg);       // the line has no trailing blanks
        strCommand.erase(nEnd);
    }
    const char* psz = strCommand.c_str();
    if (lstrcmpiA(psz, "quit") && lstrcmpiA(psz, "exit") && lstrcmpiA(psz, "stop"))
        s_bQuitWarned = false;

    if (!lstrcmpiA(psz, "status"))
        OnStatus();
    else if (!lstrcmpiA(psz, "servers"))
        OnServers();
    else if (!lstrcmpiA(psz, "dump"))
        OnDump(strArg.c_str());
    else if (!lstrcmpiA(psz, "log"))
        OnLog(strArg.c_str());
#ifdef JMX_FRAMEWORK_2011
    else if (!lstrcmpiA(psz, "suspected"))
        OnSuspected(strArg.c_str());
    else if (!lstrcmpiA(psz, "reload"))
        g_pServerApp->OnFrameCommand();
#endif
    else if (!lstrcmpiA(psz, "quit") || !lstrcmpiA(psz, "exit") || !lstrcmpiA(psz, "stop"))
        OnQuit();
    else if (!lstrcmpiA(psz, "help") || !strcmp(psz, "?"))
        OnHelp();
    else
        Print("unknown command \"%s\", help lists them", psz);
}

void ServerConsole_Close(bool bSuccess)
{
    Console_WriteLogLine(bSuccess ? 0 : 0x2000000,
                         bSuccess ? "server stopped" : "server stopped after an error");
    if (s_hStopped)
        SetEvent(s_hStopped);
}

// ---------------------------------------------------------------------------------------------
// Stop request

static HANDLE s_hStopEvent = NULL;
static HANDLE s_hStopWait = NULL;

static void FormatStopEventName(char (&szName)[64], DWORD dwProcessID)
{
    StringCchPrintfA(szName, sizeof(szName), "Global\\OpenVSRO.Stop.%u", dwProcessID);
}

static VOID CALLBACK OnStopEvent(PVOID, BOOLEAN)
{
    LogPrintf(0, "stop requested by another process");
    CServerApp::PostQuit();
}

void ServerStop_Listen()
{
    char szName[64];
    FormatStopEventName(szName, GetCurrentProcessId());
    s_hStopEvent = CreateEventA(NULL, TRUE, FALSE, szName);
    if (!s_hStopEvent)
        return;
    if (!RegisterWaitForSingleObject(&s_hStopWait, s_hStopEvent, OnStopEvent, NULL, INFINITE,
                                     WT_EXECUTEONLYONCE))
    {
        s_hStopWait = NULL;
        CloseHandle(s_hStopEvent);
        s_hStopEvent = NULL;
    }
}

void ServerStop_EndListen()
{
    // Waits for a running OnStopEvent: it uses the engine and the completion port.
    if (s_hStopWait)
        UnregisterWaitEx(s_hStopWait, INVALID_HANDLE_VALUE);
    s_hStopWait = NULL;
    // The event stays until the process ends, so that a second stop request still finds it and
    // waits for the process instead of trying another way.
}

bool ServerStop_Request(DWORD dwProcessID)
{
    char szName[64];
    FormatStopEventName(szName, dwProcessID);
    HANDLE hEvent = OpenEventA(EVENT_MODIFY_STATE, FALSE, szName);
    if (!hEvent)
        return false;
    bool bResult = SetEvent(hEvent) != FALSE;
    CloseHandle(hEvent);
    return bResult;
}
