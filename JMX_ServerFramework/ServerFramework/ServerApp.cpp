#include "ServerApp.h"

#include <iphlpapi.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tlhelp32.h>

#include "BSLib/BSDebug.h"
#include "BSLib/CrashReport.h"
#include "BSNet/Msg.h"
#include "ServerFramework/CertArch.h"
#include "ServerFramework/CertData.h"
#include "ServerFramework/CrashDump.h"
#include "ServerFramework/FileTransMgr.h"
#include "Common/Framework/MassiveMsg.h"
#include "ServerFramework/ModuleVersion.h"
#include "ServerFramework/MonitorGraph.h"
#include "ServerFramework/ServerConfig.h"
#include "ServerFramework/ServerConsole.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerFramework/ServerProcess.h"
#include "ServerFramework/ServerProcessMain.h"
#ifndef OPENVSRO_NO_UI
#include "ServerFramework/ServerFrameWindow.h"
#include "ServerFramework/ServerUiExtern.h"
#include "ServerFramework/WindowBase.h"
#endif

#include <strsafe.h>

using namespace ServerFramework;

// ---------------------------------------------------------------------------------------------
// Machine helpers

// BUG(FWAPP-003): the address is "private" when its bits are a subset of one of the masks, not
// when it has one of the prefixes (10.x is caught, but so are 2.x, 8.x and 0.x, while 172.16.x
// to 172.31.x only partly).
bool Net_IsPrivateIPv4(DWORD dwIP)
{
#ifdef JMX_FRAMEWORK_2007
    // FarmManager 0x40a4d0: 192.168.0.0/16 is not private.
    DWORD adwMask[2] = { 0xFFFFFF0A, 0xFFFF1FAC };
    for (DWORD i = 0; i < 2; ++i)
#else
    DWORD adwMask[3] = { 0xFFFFFF0A, 0xFFFF1FAC, 0xFFFFA8C0 };
    for (DWORD i = 0; i < 3; ++i)
#endif
    {
        if (dwIP == (dwIP & adwMask[i]))
            return true;
    }
    return false;
}

// Not in the originals: the PublicIP line of Server.cfg ("common" block or the module's own
// block), e.g. PublicIP "203.0.113.10". Like the usual vSRO "IP patch" of the original exes, only
// the address string changes: dwIP stays the detected address. For a machine with several
// adapters (VPN, Hyper-V) where the detected address is the wrong one. NULL without a valid
// a.b.c.d value.
static const char* ConfiguredPublicIP()
{
    std::map<std::string, std::string>::const_iterator it =
        g_ServerGlobals.mapExtra.find(std::string("PublicIP"));
    if (it == g_ServerGlobals.mapExtra.end())
        return NULL;
    const char* p = it->second.c_str();
    int nParts = 0;
    while (*p)
    {
        int nValue = 0;
        int nDigits = 0;
        while (*p >= '0' && *p <= '9' && nDigits < 4)
        {
            nValue = nValue * 10 + (*p++ - '0');
            ++nDigits;
        }
        if (!nDigits || nValue > 255)
            return NULL;
        ++nParts;
        if (*p == '.' && nParts < 4)
            ++p;
        else if (*p)
            return NULL;
    }
    return nParts == 4 ? it->second.c_str() : NULL;
}

// Not in the originals: crash reporting (BSLib/CrashReport.h), on by default. The CrashReportURL
// line of Server.cfg ("common" block or the module's own block) is the minidump URL of a Sentry /
// Breakpad compatible intake, "off" turns reporting off; without the line the URL compiled into
// the build is used (CI builds: the project's intake; local builds without the option: off).
// CrashReportEnvironment (default "production") is sent with every report.
static void ConfigureCrashReport()
{
    std::map<std::string, std::string>::const_iterator itURL =
        g_ServerGlobals.mapExtra.find(std::string("CrashReportURL"));
    std::map<std::string, std::string>::const_iterator itEnv =
        g_ServerGlobals.mapExtra.find(std::string("CrashReportEnvironment"));
    CrashReport_Configure(itURL == g_ServerGlobals.mapExtra.end() ? NULL : itURL->second.c_str(),
                          SERVER_MODULE_NAME,
                          itEnv == g_ServerGlobals.mapExtra.end() ? NULL : itEnv->second.c_str(),
                          g_ServerGlobals.szModuleDir);
}

static bool FormatIPv4(char* pszIP, DWORD dwIP)
{
    const char* pszConfigured = ConfiguredPublicIP();
    if (pszConfigured)
    {
        if (StringCchCopyA(pszIP, 16, pszConfigured))
        {
            BSAssertFail();
            return false;
        }
        return true;
    }
    if (StringCchPrintfA(pszIP, 16, "%d.%d.%d.%d", dwIP & 0xFF, (dwIP >> 8) & 0xFF,
                         (dwIP >> 16) & 0xFF, dwIP >> 24))
    {
        BSAssertFail();
        return false;
    }
    return true;
}

bool Net_GetPublicIPv4Address(char* pszIP, DWORD* pdwIP)
{
    ULONG ulSize = 0;
    *pdwIP = 0;
    if (GetIpAddrTable(NULL, &ulSize, FALSE) != ERROR_INSUFFICIENT_BUFFER)
        return false;

    MIB_IPADDRTABLE* pTable = (MIB_IPADDRTABLE*)operator new(ulSize);
    if (!GetIpAddrTable(pTable, &ulSize, FALSE))
    {
        for (DWORD i = 0; i < pTable->dwNumEntries; ++i)
        {
            DWORD dwIP = pTable->table[i].dwAddr;
            if (dwIP == 0x0100007F || !dwIP)
                continue;
            bool bPrivate = Net_IsPrivateIPv4(dwIP);
            *pdwIP = dwIP;
            if (!bPrivate)
            {
                if (pszIP && !FormatIPv4(pszIP, dwIP))
                    return false;
                break;
            }
            if (pszIP && !FormatIPv4(pszIP, dwIP))
                return false;
        }
    }
    operator delete(pTable);
    return *pdwIP != 0;
}

#ifdef JMX_FRAMEWORK_2011
// AgentServer 0x44f1e0
HANDLE SingleInstance_CreateSemaphore(const char* pszName)
{
    HANDLE hSemaphore = CreateSemaphoreA(NULL, 0, 1, pszName);
#else
HANDLE SingleInstance_CreateSemaphore()
{
    HANDLE hSemaphore = CreateSemaphoreA(NULL, 0, 1, SERVER_MODULE_NAME);
#endif
    if (hSemaphore && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        CloseHandle(hSemaphore);
        hSemaphore = NULL;
    }
    return hSemaphore;
}

void SingleInstance_Close(HANDLE* phSemaphore)
{
    if (*phSemaphore)
    {
        CloseHandle(*phSemaphore);
        *phSemaphore = NULL;
    }
}

static BOOL Semaphore_Exists(const char* pszName)
{
    HANDLE hSemaphore = CreateSemaphoreA(NULL, 0, 1, pszName);
    if (!hSemaphore)
        return FALSE;
    if (GetLastError() == ERROR_ALREADY_EXISTS)
    {
        CloseHandle(hSemaphore);
        return TRUE;
    }
    CloseHandle(hSemaphore);
    return FALSE;
}

BOOL SingleInstance_Exists(const char* pszName)
{
    if (Semaphore_Exists(pszName))
        return TRUE;
    // Not in the original: the modules of the 2011 framework (AgentServer, GlobalManager,
    // SR_ShardManager, SR_GameServer) have theirs in the global namespace, where the 2008
    // MachineManager never looked: it could not stop them and started a second one.
    std::string strGlobal("Global\\");
    strGlobal.append(pszName);
    return Semaphore_Exists(strGlobal.c_str());
}

DWORD FindOtherProcessByExeName(const char* pszExeName)
{
    // The whole exe name "<name>.exe", in any case (the original took any exe name that starts
    // with pszExeName).
    char szWanted[MAX_PATH];
    if (FAILED(StringCchPrintfA(szWanted, MAX_PATH, "%s.exe", pszExeName)))
        return 0;
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 pe;
    pe.dwSize = sizeof(pe);
    if (!Process32First(hSnapshot, &pe))
        return 0;
    DWORD dwProcessID = 0;
    for (;;)
    {
        if (GetCurrentProcessId() != pe.th32ProcessID && pe.th32ProcessID
            && !lstrcmpiA(pe.szExeFile, szWanted))
        {
            dwProcessID = pe.th32ProcessID;
            break;
        }
        if (!Process32Next(hSnapshot, &pe))
            break;
    }
    CloseHandle(hSnapshot);
    return dwProcessID;
}

// BUG(FWAPP-011): the "<module>_<x>" directory is formatted but never appended.
bool PatchFile_BuildFullPath(std::string* pPath, const char* pszSubDir, DWORD dwFileID)
{
    stdext::hash_map<DWORD, MODULE_VERSION_FILE*>::iterator it =
        g_hmapModuleVersionFile.find(dwFileID);
    if (it == g_hmapModuleVersionFile.end())
        return false;
    MODULE_VERSION_FILE* pFile = it->second;
    if (!pFile)
        return false;

    pPath->assign(g_ServerGlobals.szModuleDir, strlen(g_ServerGlobals.szModuleDir));
    if (pszSubDir && strlen(pszSubDir))
    {
        pPath->append("\\", 1);
        pPath->append(pszSubDir, strlen(pszSubDir));
    }
    pPath->append("\\", 1);
    char szDir[50];
    if (StringCchPrintfA(szDir, 50, "%d_%d", pFile->byModuleID, pFile->ab8[1]))
    {
        BSAssertFail();
        return false;
    }
    if (strlen(pFile->szPath))
    {
        pPath->append("\\", 1);
        pPath->append(pFile->szPath, strlen(pFile->szPath));
    }
    pPath->append("\\", 1);
    pPath->append(pFile->szName, strlen(pFile->szName));
    return true;
}

// ---------------------------------------------------------------------------------------------
// File transfer of served files

BOOL ServerProcess_SendFileTo_Impl(const char* pszFile, DWORD dwSessionID, DWORD dwOffset)
{
    if (!(g_FileTransMgr.m_dwFlags & FILETRANS_FLAG_SEND))
        return FALSE;
    std::string strFile(pszFile);
    return g_FileTransMgr.m_pEngine->SendFile(dwSessionID, strFile, dwOffset, -1);
}

int ServerProcess_SendFileTo(const char* pszSubDir, const char* pszName, DWORD dwSessionID,
                             const char* pszPath, DWORD dwOffset)
{
    std::string strFile;
    strFile.assign(g_ServerGlobals.szModuleDir, strlen(g_ServerGlobals.szModuleDir));
    if (g_strFileTransDir.size())
    {
        if (strFile.size())
            strFile.append("\\", 1);
        strFile.append(g_strFileTransDir, 0, std::string::npos);
    }
    if (pszSubDir && strlen(pszSubDir))
    {
        if (strFile.size())
            strFile.append("\\", 1);
        strFile.append(pszSubDir, strlen(pszSubDir));
    }
    if (pszPath && strlen(pszPath))
    {
        if (strFile.size())
            strFile.append("\\", 1);
        strFile.append(pszPath, strlen(pszPath));
    }
    if (strFile.size())
        strFile.append("\\", 1);
    strFile.append(pszName, strlen(pszName));

    if (ServerProcess_SendFileTo_Impl(strFile.c_str(), dwSessionID, dwOffset))
        return TRUE;
    LogPrintf(0x2000000, "error : SendFileTo : %s", strFile.c_str());
    return FALSE;
}

// ---------------------------------------------------------------------------------------------
// CServerApp

CServerApp::CServerApp()
{
    m_pfnLog = NULL;
    m_nPendingState = 1;
    m_dw24 = 0;
}

CServerApp::~CServerApp()
{
}

bool CServerApp::Initialize()
{
    LogPrintf(0, "initialize module");
    SetServerState(SERVER_STATE_INITIALIZING);
    return true;
}

bool CServerApp::OnWindowCreated()
{
    return true;
}

void CServerApp::SetDefaultEngineConfig()
{
    m_EngineParam.aSocket[0].nSendQueueLimit = -1;
    m_EngineParam.aSocket[1].nSendQueueLimit = -1;
    m_EngineParam.dwFlags = 3;
    m_EngineParam.nAcceptCount = 10;
    m_EngineParam.dwMaxConnectTime = 60;
    m_EngineParam.dw8C = 0x112;
    m_EngineParam.dw90 = 0x201;
    m_EngineParam.aSocket[1].dwSendMode = 1;
    m_EngineParam.aSocket[0].dwSendMode = 0;
    m_EngineParam.dwFileCacheLimit = 0;
    m_EngineParam.nSendFileType = 1;
    m_EngineParam.nRecvFileType = 1;
}

void CServerApp::OnEngineConfig()
{
}

// Ideal processor of the server threads: CPU 1 (nCPU, or 0 for RegisterMainProcessTask) when
// there is more than one, the last one otherwise.
static void MakeAffinity(THREAD_AFFINITY* pAffinity, int nCPU)
{
    int nCount = (int)g_ServerGlobals.dwProcessorCount;
    pAffinity->bRandom = FALSE;
    pAffinity->nMinCPU = nCount > nCPU ? nCPU : nCount - 1;
    pAffinity->nMaxCPU = nCount > nCPU ? nCPU : nCount - 1;
}

bool CServerApp::InitNetEngine()
{
    g_pBSNet = &m_NetEngine;
    SetDefaultEngineConfig();
    m_EngineParam.aSocket[0].dwSessionParam = SERVER_TASK_MAIN;
    m_EngineParam.aSocket[1].dwSessionParam = SERVER_TASK_MAIN;
    m_EngineParam.aSocket[1].dwSendMode = 1;
    m_EngineParam.aSocket[0].dwSendMode = 1;
    m_EngineParam.aSocket[0].nSendQueueLimit = g_ServerGlobals.nMaxSendQueDepth;
    m_EngineParam.Maintainer.dwWaitTimeout = 1000;
    m_EngineParam.Maintainer.aJobs[2].dwPeriod = 1000;
    m_EngineParam.Maintainer.dwFlags = MAINTAINER_CONFIG::FLAG_REAP_SESSIONS
                                       | MAINTAINER_CONFIG::FLAG_KEEP_ALIVE;
    m_EngineParam.Maintainer.aJobs[0].dwPeriod = 10000;
    m_EngineParam.dw8C = g_ServerGlobals.dwDebugOptionDebuggerPresent;
    m_EngineParam.dw90 = g_ServerGlobals.dwDebugOptionStandAlone;
    m_EngineParam.pfnLog = LogPrintf;
#ifdef JMX_FRAMEWORK_2011
    // AgentServer 0x430880: the engine names its message pool after the module.
    strcpy_s(m_EngineParam.szMsgPoolName, sizeof(m_EngineParam.szMsgPoolName),
             g_ServerGlobals.szServiceName);
#endif
    OnEngineConfig();
    m_EngineParam.pfnDumpMsgPool = CServerApp::LogMsgPoolEntry;
    if (!g_pBSNet->Initialize(m_EngineParam))
        return false;

    THREAD_AFFINITY affinity;
    MakeAffinity(&affinity, 1);
    return g_pBSNet->StartProactorWorkers(NETENGINE_TASK_LISTEN, 1, 0, 0, 0, &affinity)
        && g_pBSNet->StartProactorWorkers(NETENGINE_TASK_IO, 0, 0, 0, 0, &affinity)
        && g_pBSNet->StartProactorWorkers(NETENGINE_TASK_MAINTAINER, 1, 0, 0, 0, &affinity);
}

bool CServerApp::RegisterServerTasks()
{
    if (!g_pBSNet)
        BSAssertFail();
    THREAD_AFFINITY affinity;
    MakeAffinity(&affinity, 1);
#ifdef JMX_FRAMEWORK_2011
    // AgentServer 0x430a00: every failed step is shown in a message box.
    if (!g_pBSNet->RegisterProactor(SERVER_TASK_OVERLAP, NULL,
                                    &CServerProcessOverlap::classCServerProcessOverlap, NULL))
    {
        BSMessageBoxPrintf("It has been failed to register task");
        return false;
    }
    if (!g_pBSNet->StartProactorWorkers(SERVER_TASK_OVERLAP, 1, 0, 0, 0, &affinity))
    {
        BSMessageBoxPrintf("It has been failed to activate task");
        return false;
    }
    if (!RegisterMainProcessTask())
    {
        BSMessageBoxPrintf("It has been failed to initialize server task main");
        return false;
    }
    if (!FileXfer_InitEngineAndName(m_strFileTransDir.c_str()))
    {
        BSMessageBoxPrintf("It has been failed to initialize server ftp manager");
        return false;
    }
#else
    if (!g_pBSNet->RegisterProactor(SERVER_TASK_OVERLAP, NULL,
                                    &CServerProcessOverlap::classCServerProcessOverlap, NULL)
        || !g_pBSNet->StartProactorWorkers(SERVER_TASK_OVERLAP, 1, 0, 0, 0, &affinity)
        || !RegisterMainProcessTask())
    {
        return false;
    }
    if (!FileXfer_InitEngineAndName(m_strFileTransDir.c_str()))
        return false;
#endif
    LogPrintf(0, "successfully server task registered");
    return true;
}

bool CServerApp::RegisterMainProcessTask()
{
    THREAD_AFFINITY affinity;
    MakeAffinity(&affinity, 0);
#ifdef JMX_FRAMEWORK_2011
    // AgentServer 0x430b20
    if (!g_pBSNet->RegisterProactor(SERVER_TASK_MAIN, NULL,
                                    &CServerProcessMain::classCServerProcessMain, NULL))
    {
        BSMessageBoxPrintf("It has been failed to register task CServerProcessMain");
        return false;
    }
    if (!g_pBSNet->StartProactorWorkers(SERVER_TASK_MAIN, 1, 0, 0, 0, &affinity))
    {
        BSMessageBoxPrintf("It has been failed to activate task CServerProcessMain");
        return false;
    }
    return true;
#else
    return g_pBSNet->RegisterProactor(SERVER_TASK_MAIN, NULL,
                                      &CServerProcessMain::classCServerProcessMain, NULL)
        && g_pBSNet->StartProactorWorkers(SERVER_TASK_MAIN, 1, 0, 0, 0, &affinity);
#endif
}

bool CServerApp::RequestServerCertification()
{
    LogPrintf(0, "request server certification");
    SetServerState(SERVER_STATE_CERTIFYING);
    if (g_ServerGlobals.dw2B4)
    {
        g_pBSNet->AddKeepAliveTarget(g_ServerGlobals.szCertificationIP,
                                     (u_short)g_ServerGlobals.nCertificationPort,
                                     g_ServerGlobals.szCertificationBindIP, 0, 0);
        return true;
    }
    return g_pBSNet->Connect(g_ServerGlobals.szCertificationIP,
                             (u_short)g_ServerGlobals.nCertificationPort,
                             g_ServerGlobals.szCertificationBindIP, 0, 0) != 0;
}

bool CServerApp::InitLocalData()
{
    return true;
}

bool CServerApp::CreateListener()
{
    if (!g_pBSNet)
        BSAssertFail();
    if (!g_pSelfBody)
        BSAssertFail();
    if (!g_pBSNet->Listen(NULL, g_pSelfBody->wPort))
    {
        LogPrintf(0x2000000, "cannot create listener : port (%d)", g_pSelfBody->wPort);
        return false;
    }
    return true;
}

bool CServerApp::OnLocalDataInitialized()
{
    return true;
}

bool CServerApp::OnShutdown()
{
    return true;
}

bool CServerApp::InitMonitorCounters()
{
    MonitorGraph_RegisterNetEngineCounter(MONITOR_COUNTER_MSG);
    MonitorGraph_RegisterNetEngineCounter(MONITOR_COUNTER_OVERLAP);
    return true;
}

void ThreadAffinity_InitDefault(THREAD_AFFINITY* pAffinity)
{
    pAffinity->bRandom = FALSE;
    pAffinity->nMinCPU = -1;
    pAffinity->nMaxCPU = -1;
}

bool CServerApp::Shutdown()
{
    DWORD dwStart = GetTickCount();
#ifdef JMX_FRAMEWORK_2007
    // FarmManager 0x409a10
    SetServerState(7);
#else
    SetServerState(SERVER_STATE_STOPPED);
#endif
    FileXfer_ResetQueueAndState_Global();
    if (GetTickCount() - dwStart < 300)
        Sleep(300);
    if (g_pBSNet)
    {
        g_pBSNet->Shutdown();
        g_pBSNet = NULL;
    }
    OnShutdown();
    CServerApp::FreeCertArchData();
    CertData_FreeRecordListsAndIPMaps();
    return true;
}

void CServerApp::CustomDump()
{
}

#ifdef JMX_FRAMEWORK_2011
void CServerApp::OnFrameCommand()
{
}

void CServerApp::OnSuspectedUserCommand(DWORD, DWORD)
{
}
#endif

LONG CServerApp::OnControlMsg(CMsg* pMsg)
{
    switch (pMsg->GetOpcode())
    {
    case SERVER_CONTROL_LOG:
        {
            if (!m_pfnLog)
                BSAssertFail();
            std::string strText;
            DWORD dwFlags;
            *pMsg >> dwFlags;
            *pMsg >> strText;
#ifdef JMX_FRAMEWORK_2007
            // FarmManager 0x409b50
            if (dwFlags == 0x2000001)
                FatalLog_AppendLine(strText.c_str());
            m_pfnLog(dwFlags, strText.c_str());
#else
            if (dwFlags == 0x2000001 || dwFlags == 0x3000000)
                FatalLog_AppendLine(strText.c_str());
            if (dwFlags != 0x3000000)
                m_pfnLog(dwFlags, strText.c_str());
#endif
        }
        break;

    case SERVER_CONTROL_QUIT:
        CServerApp::PostQuit();
        break;

    case SERVER_CONTROL_INIT_LOCAL_DATA:
        InitLocalData();
        g_dwSelfDivisionID = g_pSelfBody->byDivisionID;
        OnLocalDataInitialized();
        InitMonitorCounters();
#ifdef JMX_FRAMEWORK_2011
        // AgentServer 0x430d20
        LogPrintf(0x2000001, "%s is initialized successfully", g_ServerGlobals.szServiceName);
#endif
        break;
    }
    if (!g_pBSNet)
        BSAssertFail();
    return g_pBSNet->ReleaseMsg(pMsg);
}

void CServerApp::SetServerState(int nState)
{
    if (g_pSelfBody)
    {
        ServerBody_SetStateAndBroadcast2005(nState, g_pSelfBody->wID, 0);
        return;
    }
    m_nPendingState = nState;
}

// ---------------------------------------------------------------------------------------------
// Diagnostic dumps

DWORD g_dwServerDumpFlags = 0;

void ServerDump_Write(DWORD dwFlags)
{
#ifdef JMX_FRAMEWORK_2011
    // AgentServer 0x4579f0: the headers also go to the fatal log.
    if (dwFlags & SERVER_DUMP_ENGINE_VERSION)
    {
        LogPrintf(0x2000001, "============== Engine Version ================");
        g_pBSNet->PrintVersion();
    }
    if (dwFlags & SERVER_DUMP_MSG_USAGE)
    {
        LogPrintf(0x2000001, "============== Msg Usage ================");
        g_pBSNet->DumpMsgPool(1, 0xFFFFFFFF);
    }
    if (dwFlags & SERVER_DUMP_CUSTOM)
    {
        LogPrintf(0x2000001, "============== Custom Dump ================");
        g_pServerApp->CustomDump();
    }
#else
    if (dwFlags & SERVER_DUMP_ENGINE_VERSION)
    {
        LogPrintf(0, "============== Engine Version ================");
        g_pBSNet->PrintVersion();
    }
    if (dwFlags & SERVER_DUMP_MSG_USAGE)
    {
        LogPrintf(0, "============== Msg Usage ================");
        g_pBSNet->DumpMsgPool(1, 0xFFFFFFFF);
    }
    if (dwFlags & SERVER_DUMP_CUSTOM)
    {
        LogPrintf(0, "============== Custom Dump ================");
        g_pServerApp->CustomDump();
    }
#endif
}

// ---------------------------------------------------------------------------------------------
// Run modes

#ifndef OPENVSRO_NO_UI
int CServerApp::RunWindowMode()
{
    if (!g_pServerApp)
        BSAssertFail();
    g_pServerApp->m_pfnLog = LogView_AppendLine_wrap;
    if (!g_pServerApp->Initialize() || !g_pServerApp->InitNetEngine())
    {
        g_pServerApp->Shutdown();
        return -1;
    }

    CServerFrameWindow* pFrame = new CServerFrameWindow;
    g_pServerFrameWindow = pFrame;
    if (!pFrame->CreateFrame())
    {
        if (g_pServerFrameWindow)
            delete g_pServerFrameWindow;
        g_pServerFrameWindow = NULL;
        g_pServerApp->Shutdown();
        return -1;
    }

    g_pServerApp->OnWindowCreated();
    MonitorGraph_StartUpdateThread();
    g_hServerFrameWnd = g_pServerFrameWindow->m_hWnd;
    // AgentServer 0x44d960: the completion port comes first, failures are shown. The older
    // framework created the port after RegisterServerTasks: a log line of a task that was
    // quicker than that got lost.
    g_hServerIOCP = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
    if (!g_pServerApp->RegisterServerTasks())
    {
#ifdef JMX_FRAMEWORK_2011
        BSMessageBoxPrintf("It has been failed to Initialize Server Task");
#endif
        g_pServerApp->Shutdown();
        return -1;
    }
    if (!g_pServerApp->RequestServerCertification())
    {
#ifdef JMX_FRAMEWORK_2011
        BSMessageBoxPrintf("It has been failed to Request Certification");
#endif
        g_pServerApp->Shutdown();
        return -1;
    }
    ServerStop_Listen();

    DWORD dwBytes = 0;
    ULONG_PTR ulKey = 0;
    LPOVERLAPPED pOverlapped = NULL;
    MSG msg;
    PeekMessageA(&msg, NULL, 0, 0, PM_NOREMOVE);
    while (msg.message != WM_QUIT)
    {
        if (!IsWindow(g_hServerFrameWnd))
            break;
        if (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            if (WindowHandlerList_Dispatch(msg.message, msg.wParam, msg.lParam) == -1)
                DispatchMessageA(&msg);
        }
        else
        {
            dwBytes = 0;
            pOverlapped = NULL;
            if (GetQueuedCompletionStatus(g_hServerIOCP, &dwBytes, &ulKey, &pOverlapped, 10))
            {
                g_pServerApp->OnControlMsg((CMsg*)pOverlapped);
            }
            else if (GetLastError() != WAIT_TIMEOUT)
            {
                if (!ulKey || !dwBytes)
                    break;
                g_pServerApp->OnControlMsg((CMsg*)pOverlapped);
            }
        }
    }

    ServerStop_EndListen();
    g_pServerFrameWindow->Destroy();
    if (g_pServerFrameWindow)
        delete g_pServerFrameWindow;
    g_pServerFrameWindow = NULL;
    MonitorGraph_StopUpdateThreadAndFreeCounters();
    g_pServerApp->Shutdown();
    CloseHandle(g_hServerIOCP);
    return 1;
}
#endif // OPENVSRO_NO_UI

// The end of the console mode after a failed step, as at its regular end.
static int StopConsoleMode(bool bSuccess)
{
    ServerStop_EndListen();
    MonitorGraph_StopUpdateThreadAndFreeCounters();
    g_pServerApp->Shutdown();
    ServerConsole_Close(bSuccess);
    return bSuccess ? 1 : -1;
}

static int FailConsoleMode(const char* pszStep)
{
    // Directly: nobody reads the completion port any more.
    Console_WriteLogLine(0x2000000, pszStep);
    return StopConsoleMode(false);
}

int CServerApp::RunConsoleMode()
{
    if (!g_pServerApp)
        BSAssertFail();
    g_pServerApp->m_pfnLog = Console_WriteLogLine;
    // First of all, as the log lines of the start go through the port.
    g_hServerIOCP = CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);
    g_ServerGlobals.bIOCPMode = TRUE;       // ServerApp_PostQuit posts to the port
    if (!g_pServerApp->Initialize())
        return FailConsoleMode("cannot initialize the module");
    if (!g_pServerApp->InitNetEngine())
        return FailConsoleMode("cannot initialize the network engine");
    MonitorGraph_StartUpdateThread();
    if (!g_pServerApp->RegisterServerTasks())
        return FailConsoleMode("cannot start the server tasks");
    if (!g_pServerApp->RequestServerCertification())
        return FailConsoleMode("cannot connect to the certification server");
    ServerConsole_StartInput();
    ServerStop_Listen();

    for (;;)
    {
        DWORD dwBytes = 0;
        ULONG_PTR ulKey = 0;
        LPOVERLAPPED pOverlapped = NULL;
        // Ends with the empty packet of PostQuit.
        if (!GetQueuedCompletionStatus(g_hServerIOCP, &dwBytes, &ulKey, &pOverlapped, INFINITE)
            || !dwBytes)
        {
            break;
        }
        if (ulKey == SERVER_CONSOLE_COMMAND_KEY)
            ServerConsole_OnCommand(pOverlapped);
        else
            g_pServerApp->OnControlMsg((CMsg*)pOverlapped);
    }
    // The port stays open: the input thread and a late log line may still post to it.
    return StopConsoleMode(true);
}

// ---------------------------------------------------------------------------------------------
// Startup

static int StartupError(HANDLE* phSemaphore, const char* pszBoxFormat, const char* pszFileText)
{
    BSMessageBoxPrintf(pszBoxFormat, SERVER_MODULE_NAME);
    CServerApp::WriteStartupErrorFile(SERVER_MODULE_NAME, pszFileText);
    SingleInstance_Close(phSemaphore);
    return -1;
}

int CServerApp::Startup(HINSTANCE hInstance, const char* pszCmdLine)
{
    srand(GetTickCount());
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    g_ServerGlobals.dwProcessorCount = si.dwNumberOfProcessors;
    g_ServerGlobals.dwMainThreadID = GetCurrentThreadId();
    g_ServerGlobals.bIOCPMode = FALSE;
    g_ServerGlobals.hInstance = hInstance;
#ifdef JMX_FRAMEWORK_2011
    // AgentServer 0x433e40: the service name is copied with its field size and the semaphore
    // lives in the global namespace.
    if (StringCchCopyA(g_ServerGlobals.szServiceName, 64, SERVER_MODULE_NAME)
        || StringCchCopyA(g_ServerGlobals.szCommandLine, MAX_PATH, pszCmdLine))
    {
        BSAssertFail();
        return -1;
    }

    std::string strSemaphore("Global\\");
    strSemaphore.append(SERVER_MODULE_NAME);
    HANDLE hSemaphore = SingleInstance_CreateSemaphore(strSemaphore.c_str());
#else
    if (StringCchCopyA(g_ServerGlobals.szServiceName, 64, SERVER_MODULE_NAME)
        || StringCchCopyA(g_ServerGlobals.szCommandLine, MAX_PATH, pszCmdLine))
    {
        BSAssertFail();
        return -1;
    }

    HANDLE hSemaphore = SingleInstance_CreateSemaphore();
#endif

    char szPath[MAX_PATH];
    char szDrive[MAX_PATH];
    char szDir[MAX_PATH];
    char szName[MAX_PATH];
    char szExt[MAX_PATH];
    GetModuleFileNameA(hInstance, szPath, MAX_PATH);
    _splitpath_s(szPath, szDrive, MAX_PATH, szDir, MAX_PATH, szName, MAX_PATH, szExt, MAX_PATH);
    szDir[strlen(szDir) - 1] = 0;
    if (StringCchPrintfA(g_ServerGlobals.szModuleDir, MAX_PATH, "%s%s", szDrive, szDir))
    {
        BSAssertFail();
        SingleInstance_Close(&hSemaphore);
        return -1;
    }
    g_ServerGlobals.dwDebugOptionDebuggerPresent = 0x112;
    g_ServerGlobals.dwDebugOptionStandAlone = 0x201;
    g_ServerGlobals.bDumpMsgPool = FALSE;
    g_ServerGlobals.nMaxSendQueDepth = -1;
    g_ServerGlobals.bPromptAtClose = FALSE;
    g_ServerGlobals.dw2B4 = SERVER_CERTIFICATION_KEEP_ALIVE;
    g_ServerGlobals.bWritePerfLogToText = FALSE;

    // Server.cfg comes before everything that can fail: it says whether an error may show a
    // message box, and whether ServerFrameworkRes.dll is needed at all.
    bool bConfigLoaded = ServerConfig_Load();
    SERVER_UI nUI = ServerUI_FromCommandLine(pszCmdLine);
    if (nUI == SERVER_UI_DEFAULT)
        nUI = (SERVER_UI)g_ServerGlobals.nServerUI;
#ifdef OPENVSRO_NO_UI
    bool bConsole = true;
#else
    bool bConsole = nUI == SERVER_UI_CONSOLE;
#endif
    if (bConsole && !ServerConsole_Open())
    {
        return StartupError(&hSemaphore, "cannot open a console",
                            "console mode needs a console or a redirected standard output");
    }
    // Checked after the module directory is known: the error file goes next to the exe.
    if (!hSemaphore)
    {
        return StartupError(&hSemaphore, "cannot create semaphore : module already executing",
                            "cannot create semaphore : module already executing");
    }
#ifdef OPENVSRO_NO_UI
    if (nUI == SERVER_UI_WINDOW)
        Console_WriteLogLine(0x1000000, "this build has no server window (NO_UI): console mode");
#else
    if (!bConsole)
    {
#ifdef _WIN64
        // A DLL of resources only (menus, icons); as a data file the 32-bit original will do.
        g_hServerFrameworkRes = LoadLibraryExA("ServerFrameworkRes.dll", NULL, LOAD_LIBRARY_AS_DATAFILE);
#else
        g_hServerFrameworkRes = LoadLibraryA("ServerFrameworkRes.dll");
#endif
        if (!g_hServerFrameworkRes)
        {
            return StartupError(&hSemaphore, "cannot load ServerFrameworkRes.dll",
                                "cannot load ServerFrameworkRes.dll");
        }
    }
#endif
    if (!bConfigLoaded)
    {
        return StartupError(&hSemaphore,
                            "can't find server.cfg or failed to parse server config block [%s]",
                            "paring config error");
    }
    if (!strlen(g_ServerGlobals.szCertificationIP) && ServerName_CompareCertification())
    {
        return StartupError(&hSemaphore, "there is no assigned ip for certifying server [%s]",
                            "certification ip is void");
    }
    if (!Net_GetPublicIPv4Address(g_ServerGlobals.szPublicIP, &g_ServerGlobals.dwPublicIP))
    {
        return StartupError(&hSemaphore, "failed to identify public ip of this machine",
                            "cannot identity machine public ip");
    }

    ConfigureCrashReport();     // not in the originals
    CrashDump_InstallFilter();
    BSDebugSetFlags(g_ServerGlobals.dwDebugOptionDebuggerPresent,
                    g_ServerGlobals.dwDebugOptionStandAlone);
#ifndef OPENVSRO_NO_UI
    if (!bConsole)
    {
        CServerApp::RunWindowMode();
        FreeLibrary(g_hServerFrameworkRes);
        SingleInstance_Close(&hSemaphore);
        return 0;
    }
#endif
    int nResult = CServerApp::RunConsoleMode();
    SingleInstance_Close(&hSemaphore);
    return nResult == 1 ? 0 : -1;
}
