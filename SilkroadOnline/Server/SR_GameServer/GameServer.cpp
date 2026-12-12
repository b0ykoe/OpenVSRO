#include "SR_GameServer/GameServer.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifndef OPENVSRO_NO_UI
#include <shellapi.h>
#endif
#include <tlhelp32.h>

#include "BSNet/IBSNet.h"
#include "ServerFramework/LogQueue.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerFramework/ServerProcess.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/QuestManager.h"
#ifndef OPENVSRO_NO_UI
#include "ServerFramework/ServerFrameWindow.h"
#include "SR_GameServer/DisplayWindow.h"
#endif

using namespace ServerFramework;

extern IBSNet* g_pBSNet;

CGameServer g_GameServer;

volatile LONG g_bGameServerWatchdogRun = 1;
HANDLE g_hGameServerWatchdogThread;

// _WinMain@16 (0x401110, between the destructor 0x4010f0 and vf02 0x401130): the application
// object into g_pServerApp (0xC82788), then the framework start-up (0x936080) with the module
// handle and the command line. The CRT entry WinMainCRTStartup (0x9DEEB7 -> 0x9DECD7) calls it.
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR lpCmdLine, int)
{
    g_pServerApp = &g_GameServer;
    int nResult = ServerFramework::CServerApp::Startup(hInstance, lpCmdLine);
    // Not in the original, which returns here: the server is down and everything is saved, and the
    // process ends without the destructors of the static objects. Their order is the linker's, and
    // the triggers of a world layer that was still open went back to pools that were gone (a crash
    // at every stop). The CRT runs no _onexit function either, so LogOnExit is left for what it
    // is there for: an exit() in the running server.
    fflush(NULL);
    _exit(nResult);
    return nResult;
}

// ---------------------------------------------------------------------------------------------
// Endless loop checker

static const char* const s_pszLoopLog = "EndlessLoopChecker.log";

bool CGameServer::IsProcessRunning(std::string strName)
{
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPALL, 0);
    PROCESSENTRY32 pe;
    pe.dwSize = sizeof(pe);
    Process32First(hSnapshot, &pe);
    while (Process32Next(hSnapshot, &pe))
    {
        std::string strExe(pe.szExeFile, strlen(pe.szExeFile));
        if (strName.find(strExe.c_str(), 0, strExe.size()) != std::string::npos)
        {
            CloseHandle(hSnapshot);
            return true;
        }
    }
    CloseHandle(hSnapshot);
    return false;
}

DWORD WINAPI CGameServer::EndlessLoopCheckerThread(LPVOID)
{
    DWORD adwLoopTick[10] = { 0 };
    DWORD adwCheckTick[10] = { 0 };
    int nNext = 0;
    DWORD dwThreshold = 30000;
    DWORD dwTraceCount = 0;
    DWORD dwStuckTick = 0;      // the loop tick of the first trace
    DWORD dwLastStuckTick = 0;
    DWORD dwTraceTime = 0;      // GetTickCount of the last trace
    while (g_bGameServerWatchdogRun)
    {
        DWORD dwPrevStuckTick = dwLastStuckTick;
        if (!g_pMainProcess)
            BSAssertFail();
        volatile LONG lTick = 0;
        InterlockedExchange(&lTick, g_pMainProcess->m_dwLoopTick);
        DWORD dwTick = (DWORD)lTick;
        // Until the main process' loop has turned once (tick 0) the thread sleeps and checks
        // again (the binary jumps back without sleeping and spins).
        if (!dwTick)
        {
            Sleep(1000);
            continue;
        }
        if (dwStuckTick)
        {
            if (dwPrevStuckTick != dwTick)
            {
                // The loop moved on since the first trace.
                LogFile_AppendTimestampedLine(s_pszLoopLog,
                    "[Reset] endless loop or serious lag detected!!! [count-%d,lastdumptime-%d,"
                    "lastprocesstime-%d", dwTraceCount, dwPrevStuckTick, dwTick);
                dwTraceCount = 0;
                dwThreshold = 30000;
                dwStuckTick = 0;
                dwLastStuckTick = 0;
                dwTraceTime = 0;
                continue;
            }
            dwTick = dwTraceTime;
        }
        DWORD dwNow = GetTickCount();
        adwLoopTick[nNext] = dwTick;
        adwCheckTick[nNext] = dwNow;
        ++nNext;
        DWORD dwDiff = dwNow - dwTick;
        if (nNext >= 10)
            nNext = 0;
        if (abs((int)dwDiff) > (int)dwThreshold)
        {
            LogFile_AppendTimestampedLine(s_pszLoopLog, "EndlessLoop Check!!");
            LogFile_AppendTimestampedLine(s_pszLoopLog, "  LastUpdateTick  LoopCheckTick");
            for (int i = nNext; i < 10; ++i)
                LogFile_AppendTimestampedLine(s_pszLoopLog, "    %u    %u", adwLoopTick[i],
                                              adwCheckTick[i]);
            for (int i = 0; i < nNext; ++i)
                LogFile_AppendTimestampedLine(s_pszLoopLog, "    %u    %u", adwLoopTick[i],
                                              adwCheckTick[i]);
            if (!IsDebuggerPresent())
            {
                if (dwTraceCount > 3)
                {
                    LogFile_AppendTimestampedLine(s_pszLoopLog,
                        "[Shutdown] endless loop or serious lag detected");
#ifndef OPENVSRO_NO_UI
                    ShellExecuteA(NULL, "open", "userdump\\userdump.exe", "SR_GameServer.exe",
                                  NULL, SW_SHOW);
#else
                    char szUserDump[] = "userdump\\userdump.exe SR_GameServer.exe";
                    STARTUPINFOA si = { sizeof(si) };
                    PROCESS_INFORMATION pi;
                    if (CreateProcessA(NULL, szUserDump, NULL, NULL, FALSE, 0, NULL, NULL, &si,
                                       &pi))
                    {
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                    }
#endif
                    do
                    {
                        Sleep(1000);
                    }
                    while (CGameServer::IsProcessRunning(std::string("userdump.exe", 12)));
                    exit(0);
                }
                if (dwTraceCount)
                {
                    LogFile_AppendTimestampedLine(s_pszLoopLog,
                        "[Trace Count %d] endless loop or serious lag detected [updatetime-%d,"
                        "lastprocesstime-%d]", dwTraceCount, dwDiff, dwStuckTick);
                }
                else
                {
                    dwStuckTick = dwTick;
                    dwThreshold = 10000;
                    LogFile_AppendTimestampedLine(s_pszLoopLog,
                        "[Startup] endless loop or serious lag detected [updatetime-%d,"
                        "lastprocesstime-%d]", dwDiff, dwTick);
                }
                dwLastStuckTick = dwStuckTick;
                dwTraceTime = GetTickCount();
                BSAssertFail();
                ++dwTraceCount;
            }
        }
        Sleep(1000);
    }
    return 0;
}

BOOL GameServer_StartEndlessLoopChecker()
{
    DWORD dwThreadID = 0;
    g_hGameServerWatchdogThread = CreateThread(NULL, 0, CGameServer::EndlessLoopCheckerThread,
                                               NULL, 0, &dwThreadID);
    return SetThreadPriority(g_hGameServerWatchdogThread, THREAD_PRIORITY_BELOW_NORMAL);
}

int __cdecl CGameServer::LogOnExit()
{
    FatalLog_AppendLine("OnExit() Called");
    BSAssertFail();
    return 0;
}

// Function (0x4016f0, the SIGABRT handler of RegisterMainProcessTask).
void __cdecl CGameServer::OnAbort(int)
{
    FatalLog_AppendLine("OnAbort() Called");
    BSAssertFail();
}

// ---------------------------------------------------------------------------------------------
// CGameServer

// Window mode only.
bool CGameServer::OnWindowCreated()
{
#ifndef OPENVSRO_NO_UI
    CServerChildWindowBase* pView = DisplayWindow_New();
    static_cast<CDisplayWindow*>(pView)->Create(g_pServerFrameWindow->m_hInstance, g_pServerFrameWindow->GetHWnd());
    g_pServerFrameWindow->AddChildView(pView);
#endif
    return true;
}

// Registers a task class and starts one worker (pAffinity NULL: no affinity).
static bool RegisterTask(DWORD dwTaskID, CRuntimeClass* pClass, THREAD_AFFINITY* pAffinity)
{
    return g_pBSNet->RegisterProactor(dwTaskID, NULL, pClass, NULL)
        && g_pBSNet->StartProactorWorkers(dwTaskID, 1, 0, 0, 0, pAffinity);
}

// Stores the task in a slot of the main process, asserting that the slot was empty. The task
// is looked up before the main process is.
static void StoreOverlapTask(int nSlot, DWORD dwTaskID)
{
    CTask* pTask = g_pBSNet->GetProactor(dwTaskID);
    CMainProcess* pMain = GetSingleton_CMainProcess();
    if (pMain->m_apOverlapTask[nSlot])
        BSAssertFail();
    pMain->m_apOverlapTask[nSlot] = pTask;
}

bool CGameServer::RegisterMainProcessTask()
{
    _onexit(CGameServer::LogOnExit);
    signal(SIGABRT, CGameServer::OnAbort);
    BSInstallSETranslator();
    if (!g_pBSNet)
        BSAssertFail();

    // The overlap tasks of the database jobs run on CPUs 2..3.
    THREAD_AFFINITY affinity;
    affinity.bRandom = TRUE;
    affinity.nMinCPU = 2;
    affinity.nMaxCPU = 3;

    if (!RegisterTask(GS_TASK_MAIN, &CMainProcess::classCMainProcess, NULL))
        return false;
    if (!g_pMainProcess)
        BSAssertFail();
    CMainProcess* pMain = g_pMainProcess;
    CTask* pMainTask = g_pBSNet->GetProactor(GS_TASK_MAIN);
    if (pMain->m_pMainTask)
        BSAssertFail();
    pMain->m_pMainTask = pMainTask;

    CRuntimeClass* pOverlap = &CServerProcessOverlap::classCServerProcessOverlap;
    if (!RegisterTask(GS_TASK_OVERLAP, pOverlap, NULL)
        || !RegisterTask(GS_TASK_OVERLAP_B, pOverlap, NULL)
        || !RegisterTask(GS_TASK_OVERLAP_C, pOverlap, &affinity)
        || !RegisterTask(GS_TASK_OVERLAP_D, pOverlap, &affinity))
        return false;
    StoreOverlapTask(0, GS_TASK_OVERLAP);
    StoreOverlapTask(1, GS_TASK_OVERLAP_B);
    StoreOverlapTask(2, GS_TASK_OVERLAP_C);
    StoreOverlapTask(3, GS_TASK_OVERLAP_D);

    if (!RegisterTask(GS_TASK_OVERLAP_E, pOverlap, &affinity))
        return false;
    StoreOverlapTask(4, GS_TASK_OVERLAP_E);
    if (!RegisterTask(GS_TASK_OVERLAP_F, pOverlap, &affinity))
        return false;
    StoreOverlapTask(5, GS_TASK_OVERLAP_F);
    if (!RegisterTask(GS_TASK_OVERLAP_G, pOverlap, &affinity))
        return false;
    StoreOverlapTask(6, GS_TASK_OVERLAP_G);
    return true;
}

bool CGameServer::OnLocalDataInitialized()
{
    srand(1);
    srand((unsigned)time(NULL));
    CERT_SHARD* pShard = g_pSelfBody->pShard;
    CShardDB* pDB = GetSingleton_CShardDB();
    if (!pDB->Connect((const char*)pShard + 0x24, (const char*)pShard + 0x124))
    {
        LogPrintf(0x2000001, "DB Connection Failed!");
        return false;
    }
    LogPrintf(0, "InitializeDB is Successful");
    if (!GetSingleton_CShardDB()->RegisterRefTables())
    {
        LogPrintf(0x2000001, "Failed To Load Reference Data");
        return false;
    }
    LogPrintf(0, "LoadReferenceData is Successful");
    if (!GetSingleton_CShardDB()->RegisterInstanceTables())
    {
        LogPrintf(0x2000001, "Failed To Setup Instance Data");
        return false;
    }
    LogPrintf(0, "SetupInstanceDataAccess is Successful");
    if (!GetSingleton_CMainProcess()->InitGame())
    {
        LogPrintf(0x2000001, "Failed To Init Local Data");
        return false;
    }
    GetSingleton_CShardDB();
    SetServerState(4);
    LogPrintf(0, "InitializeLocalData() Succeeded!!!");
    GameServer_StartEndlessLoopChecker();
    return true;
}

bool CGameServer::OnShutdown()
{
    g_bGameServerWatchdogRun = 0;
    if (g_hGameServerWatchdogThread)
    {
        CloseHandle(g_hGameServerWatchdogThread);
        g_hGameServerWatchdogThread = NULL;
    }
    GetSingleton_CShardDB()->Disconnect();
    return true;
}

void CGameServer::CustomDump()
{
    GetSingleton_CGame();
    if (!g_pGObjFactory)
        BSAssertFail();
    g_pGObjFactory->Dump();
}

void CGameServer::OnFrameCommand()
{
    GetSingleton_CQuestManager()->ResetScripts();
}
