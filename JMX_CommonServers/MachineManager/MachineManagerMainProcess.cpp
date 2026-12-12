#include "MachineManagerMainProcess.h"

#include <stdlib.h>
#include <string.h>

#include "MachineManager.h"
#include "PerfCounter.h"
#include "ServerFramework/CertArch.h"
#include "ServerFramework/ServerApp.h"
#include "ServerFramework/ServerConfig.h"
#include "ServerFramework/ServerConsole.h"
#include "ServerFramework/ServerDataExtern.h"

#include <strsafe.h>

using namespace ServerFramework;

BS_IMPLEMENT_DYNCREATE(CMachineManagerMainProcess, &CServerProcessMain::classCServerProcessMain)

bool CMachineManagerMainProcess::BuildModuleExePath(char* pszPath, const char* pszName)
{
    if (FAILED(StringCchCopyA(pszPath, MAX_PATH, g_ServerGlobals.szModuleDir))
        || FAILED(StringCchCatA(pszPath, MAX_PATH, "\\"))
        || FAILED(StringCchCatA(pszPath, MAX_PATH, pszName))
        || FAILED(StringCchCatA(pszPath, MAX_PATH, ".exe")))
    {
        BSAssertFail();
        return false;
    }
    return true;
}

// Asks the process to stop (ServerStop_Request, with or without a window) and waits for it. An
// original server knows only its window: WM_CLOSE to the window named after the module. A process
// that does not end in time is terminated. (The original only posted WM_CLOSE: a server without a
// window never got it and was always terminated, MM-003.)
bool CMachineManagerMainProcess::CloseOrTerminateProcess(const char* pszName)
{
    DWORD dwProcessID = 0;
#ifndef OPENVSRO_NO_UI
    HWND hWnd = FindWindowA(pszName, pszName);
    if (hWnd)
        GetWindowThreadProcessId(hWnd, &dwProcessID);
#endif
    if (!dwProcessID)
        dwProcessID = FindOtherProcessByExeName(pszName);
    if (!dwProcessID)
        return false;
    HANDLE hProcess = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, dwProcessID);
    if (!hProcess)
    {
        LogPrintf(0x1000000, "cannot open server process : %s (error %d)", pszName,
                  GetLastError());
        return false;
    }

    bool bRequested = ServerStop_Request(dwProcessID);
    // SR_ShardManager writes its data back first, which takes longer than the original's 15 s: a
    // server that knows about the request gets more time.
    DWORD dwTimeout = bRequested ? 120000 : 15000;
#ifndef OPENVSRO_NO_UI
    if (!bRequested && hWnd)
    {
        PostMessageA(hWnd, WM_CLOSE, 0, 0);
        bRequested = true;
    }
#endif
    if (CMachineManager::FindShutdownProcessTimeoutConfig())
        dwTimeout = atol(CMachineManager::FindShutdownProcessTimeoutConfig());
    DWORD dwStart = GetTickCount();
    DWORD dwWait;
    do
    {
        // A server that is still starting cannot be asked yet: tried again until it can.
        dwWait = WaitForSingleObject(hProcess, bRequested ? dwTimeout : 250);
        if (!bRequested)
            bRequested = ServerStop_Request(dwProcessID);
    } while (dwWait == WAIT_TIMEOUT && GetTickCount() - dwStart < dwTimeout);
    if (dwWait == WAIT_TIMEOUT)
    {
        TerminateProcess(hProcess, (UINT)-1);
        LogPrintf(0x1000000, "terminate server process abnormaly : %s", pszName);
    }
    CloseHandle(hProcess);
    return true;
}

// ---------------------------------------------------------------------------------------------
// CMachineManagerMainProcess

CMachineManagerMainProcess::CMachineManagerMainProcess()
{
}

CMachineManagerMainProcess::~CMachineManagerMainProcess()
{
}

BOOL CMachineManagerMainProcess::Initialize(void* pOwner, void* pParam)
{
    return CServerProcessMain::Initialize(pOwner, pParam) != FALSE;
}

void CMachineManagerMainProcess::InitMsgHandlers()
{
    CServerProcessMain::InitMsgHandlers();
    RegisterHandler(MACHINE_MSG_START_PROCESS_REQ, &CMachineManagerMainProcess::OnMsg_6301);
    RegisterHandler(MACHINE_MSG_STOP_PROCESS_REQ, &CMachineManagerMainProcess::OnMsg_6302);
    RegisterHandler(MACHINE_MSG_PERF_STATS_REQ, &CMachineManagerMainProcess::OnMsg_6304);
}

static void WriteResult(CMsg* pReply, BYTE byResult, BYTE byError)
{
    pReply->WriteBytes(&byResult, 1);
    pReply->WriteBytes(&byError, 1);
}

// {BYTE module ID}: (re)starts <module dir>\<module name>.exe with the module directory as
// current directory. A running instance is stopped first.
void CMachineManagerMainProcess::OnMsg_6301(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    BYTE byModuleID;
    *pMsg >> byModuleID;
    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(MACHINE_MSG_START_PROCESS_ACK);
    if (!g_pSelfBody)
    {
        WriteResult(pReply, 2, MACHINE_ERROR_NOT_CERTIFIED);
    }
    else
    {
        CERT_MODULE* pModule = CertModule_FindById(byModuleID);
        if (!pModule)
        {
            WriteResult(pReply, 2, MACHINE_ERROR_UNKNOWN_MODULE);
        }
        else
        {
            const char* pszName = pModule->szName;
            if (SingleInstance_Exists(pszName))
                CMachineManagerMainProcess::CloseOrTerminateProcess(pszName);
            char szPath[MAX_PATH];
            // the start is tried with whatever the path holds
            if (!CMachineManagerMainProcess::BuildModuleExePath(szPath, pszName))
                LogPrintf(0x1000000, "GetProcessName() Failed!");
            STARTUPINFOA si;
            memset(&si, 0, sizeof(si));
            PROCESS_INFORMATION pi;
            memset(&pi, 0, sizeof(pi));
            si.cb = sizeof(si);
            // CREATE_NEW_CONSOLE: a console server gets its own one, so that Ctrl+C in
            // MachineManager's console does not stop it too. No effect on a window program.
            if (CreateProcessA(szPath, szPath, NULL, NULL, FALSE, CREATE_NEW_CONSOLE, NULL,
                               g_ServerGlobals.szModuleDir, &si, &pi))
            {
                // The new process runs on its own: its handles are not needed.
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                BYTE byResult = 1;
                pReply->WriteBytes(&byResult, 1);
            }
            else
            {
                LogPrintf(0x2000000, "invalid path : %s", szPath);
                WriteResult(pReply, 2, MACHINE_ERROR_PROCESS);
            }
        }
    }
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
}

// {BYTE module ID}: stops the running module.
void CMachineManagerMainProcess::OnMsg_6302(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    BYTE byModuleID;
    *pMsg >> byModuleID;
    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(MACHINE_MSG_STOP_PROCESS_ACK);
    if (!g_pSelfBody)
    {
        WriteResult(pReply, 2, MACHINE_ERROR_NOT_CERTIFIED);
    }
    else
    {
        CERT_MODULE* pModule = CertModule_FindById(byModuleID);
        if (!pModule)
        {
            WriteResult(pReply, 2, MACHINE_ERROR_UNKNOWN_MODULE);
        }
        else if (!SingleInstance_Exists(pModule->szName))
        {
            WriteResult(pReply, 2, MACHINE_ERROR_PROCESS);
        }
        else
        {
            CMachineManagerMainProcess::CloseOrTerminateProcess(pModule->szName);
            BYTE byResult = 1;
            pReply->WriteBytes(&byResult, 1);
        }
    }
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
}

// Collects the counters and answers {1, processor (value, min, max, mean), memory (...)};
// a counter PDH did not accept is sent as zeros.
void CMachineManagerMainProcess::OnMsg_6304(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    PerfCounter_CollectAll();
    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(MACHINE_MSG_PERF_STATS_ACK);
    BYTE byResult = 1;
    pReply->WriteBytes(&byResult, 1);
    for (int nIndex = PERF_COUNTER_PROCESSOR; nIndex <= PERF_COUNTER_MEMORY; ++nIndex)
    {
        LONG lValue = 0;
        LONG lMin = 0;
        LONG lMax = 0;
        LONG lMean = 0;
        PerfCounter_GetValues(nIndex, &lValue, &lMin, &lMax, &lMean);
        pReply->WriteBytes(&lValue, 4);
        pReply->WriteBytes(&lMin, 4);
        pReply->WriteBytes(&lMax, 4);
        pReply->WriteBytes(&lMean, 4);
    }
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
}
