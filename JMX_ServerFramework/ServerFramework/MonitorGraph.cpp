#include "MonitorGraph.h"

#include <string.h>
#include <map>
#include <string>

#include "BSLib/BSDebug.h"
#include "BSLib/thread/SynchObject.h"
#include "BSNet/IBSNet.h"
#include "Common/Framework/MassiveMsg.h"
#ifndef OPENVSRO_NO_UI
#include "ServerFramework/ServerMoniterView.h"
#endif
#ifdef JMX_FRAMEWORK_2011
#include <stdlib.h>
#include "ServerFramework/ServerConfig.h"
#include "ServerFramework/ServerDataExtern.h"
#endif

ServerFramework::CServerMoniterView* g_pMonitorGraphView = NULL;

namespace
{

typedef std::map<DWORD, MONITOR_COUNTER*> CounterMap;

CounterMap          s_mapCounter;       // 0x53B878
CCriticalSectionBS  s_csCounter;        // 0x53B884
HANDLE              s_hUpdateThread;    // 0x4F9CE0
HANDLE              s_hStopEvent;       // 0x4F9CE4
// Not in the originals: the counters run without a server window too (the originals test
// g_pServerFrameWindow in each function), and their names are kept for the console.
bool                s_bRunning;
std::map<DWORD, std::string> s_mapCounterName;

// Name of a counter ID without a name of its own (CP949).
const char s_szUnknownCounter[] = "\xC0\xCC\xB0\xD4\xB9\xB9\xB3\xC4?";

#ifdef JMX_FRAMEWORK_2011
DWORD               s_dwLastMsgDumpTick;    // AgentServer 0x56BAC0
#endif

// The graph of a new counter in the monitor view, if there is one; called with s_csCounter held.
void ShowCounter(DWORD dwID, const char* pszName, MONITOR_COUNTER* pCounter)
{
    s_mapCounterName[dwID] = pszName;
#ifndef OPENVSRO_NO_UI
    if (g_pServerFrameWindow && g_pMonitorGraphView)
        g_pMonitorGraphView->AddGraph(dwID, pszName, pCounter);
#endif
}

} // namespace

#ifdef JMX_FRAMEWORK_2011
int     g_nMsgCountOfDumpTrigger = 0;           // AgentServer 0x4E9B2C
DWORD   g_dwMsgDumpTriggerElapseTick = 0;       // AgentServer 0x4E9B30

void MonitorGraph_ReadMsgDumpConfig()
{
    const char* pszValue = ServerConfig_FindExtraValue("MsgCountOfDumpTrigger");
    if (pszValue)
        g_nMsgCountOfDumpTrigger = atol(pszValue);
    pszValue = ServerConfig_FindExtraValue("MsgDumpTriggerElapseTick");
    if (pszValue)
        g_dwMsgDumpTriggerElapseTick = atol(pszValue);
    else
        g_dwMsgDumpTriggerElapseTick = 10000;
}

// AgentServer 0x4367e0 (the guarded part of the MsgCount counter).
static void MonitorGraph_DumpMsgPool(IBSNet* pNet)
{
    __try
    {
        LogPrintf(0x2000001, "============== Msg Usage ================");
        pNet->DumpMsgPool(1, g_nMsgCountOfDumpTrigger);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        LogPrintf(0x2000001, "It has been failed to write Msg Dump!");
    }
}
#endif

void MonitorGraph_StartUpdateThread()
{
#ifndef OPENVSRO_NO_UI
    g_pMonitorGraphView = ServerFrameWindow_GetMonitorView();
#endif
    s_bRunning = true;
#ifdef JMX_FRAMEWORK_2011
    // AgentServer 0x436130
    MonitorGraph_ReadMsgDumpConfig();
#endif
    s_hStopEvent = CreateEventA(NULL, FALSE, FALSE, NULL);
    DWORD dwThreadID;
    s_hUpdateThread = CreateThread(NULL, 0, MonitorGraph_UpdateThreadProc, NULL, 0,
                                   &dwThreadID);
}

void MonitorGraph_StopUpdateThreadAndFreeCounters()
{
    if (s_hStopEvent)
    {
        SetEvent(s_hStopEvent);
        WaitForSingleObject(s_hUpdateThread, INFINITE);
        CloseHandle(s_hStopEvent);
        CloseHandle(s_hUpdateThread);
        s_hStopEvent = NULL;
        s_hUpdateThread = NULL;
    }
    for (CounterMap::iterator it = s_mapCounter.begin(); it != s_mapCounter.end(); ++it)
        delete it->second;
    s_mapCounter.clear();
    s_mapCounterName.clear();
    s_bRunning = false;
}

void MonitorGraph_EnumCounters(PFN_MONITOR_COUNTER_ENUM pfnEnum)
{
    CSingleLockBS lock(&s_csCounter, TRUE);
    for (CounterMap::iterator it = s_mapCounter.begin(); it != s_mapCounter.end(); ++it)
        pfnEnum(s_mapCounterName[it->first].c_str(), it->second->fValue);
}

DWORD WINAPI MonitorGraph_UpdateThreadProc(LPVOID)
{
    while (WaitForSingleObject(s_hStopEvent, 1000) == WAIT_TIMEOUT)
    {
        CSingleLockBS lock(&s_csCounter, TRUE);
        for (CounterMap::iterator it = s_mapCounter.begin(); it != s_mapCounter.end(); ++it)
        {
            MONITOR_COUNTER* pCounter = it->second;
            if (!pCounter->pfnUpdate)
                BSAssertFail();
            pCounter->pfnUpdate(pCounter);
        }
    }
    return 0;
}

void MonitorGraph_AddCounterLocked(DWORD dwID, const char* pszName, MONITOR_COUNTER* pCounter)
{
    CSingleLockBS lock(&s_csCounter, TRUE);
    if (!s_bRunning)
        return;
    pCounter->dwMaxSamples = 100;
    if (s_mapCounter.find(dwID) == s_mapCounter.end())
    {
        s_mapCounter.insert(CounterMap::value_type(dwID, pCounter));
        ShowCounter(dwID, pszName, pCounter);
    }
    else
    {
        BSAssertFail();
    }
}

void MonitorGraph_RemoveCounterLocked(DWORD dwID)
{
    CSingleLockBS lock(&s_csCounter, TRUE);
    if (!s_bRunning)
        return;
    CounterMap::iterator it = s_mapCounter.find(dwID);
    if (it != s_mapCounter.end())
    {
        s_mapCounter.erase(it);
        s_mapCounterName.erase(dwID);
#ifndef OPENVSRO_NO_UI
        if (g_pServerFrameWindow && g_pMonitorGraphView)
            g_pMonitorGraphView->RemoveGraph(dwID);
#endif
    }
}

void MonitorGraph_RegisterNetEngineCounter(DWORD dwID)
{
    CSingleLockBS lock(&s_csCounter, TRUE);
    if (!s_bRunning)
        return;

    MONITOR_COUNTER* pCounter = new MONITOR_COUNTER;
    pCounter->dwMaxSamples = 100;      // as MonitorGraph_AddCounterLocked
    pCounter->dw4 = 0;
    pCounter->fValue = 0;
    pCounter->dwSampleCount = 0;
    pCounter->dw14 = 0;
    pCounter->pfnUpdate = MonitorGraph_ReadNetEngineCounter;
    const char* pszName = s_szUnknownCounter;
    pCounter->dwID = dwID;
    switch (dwID)
    {
    case MONITOR_COUNTER_MSG:           pszName = "MsgCount";           break;
    case MONITOR_COUNTER_SESSION:       pszName = "SessionCount";       break;
    case MONITOR_COUNTER_SOCK_TCP:      pszName = "SockTCPCount";       break;
    case MONITOR_COUNTER_CLASS_LINK:    pszName = "ClassLinkCount";     break;
    case MONITOR_COUNTER_ACCEPT:        pszName = "AcceptCount";        break;
    case MONITOR_COUNTER_USED_FILE:     pszName = "UsedFileCount";      break;
    case MONITOR_COUNTER_CACHED_FILE:   pszName = "CachedFileCount";    break;
    case MONITOR_COUNTER_MASSIVE_MSG:   pszName = "MassiveMsgCount";    break;
    case MONITOR_COUNTER_OVERLAP:       pszName = "OverlapCount";       break;
    default:
        BSAssertFail();
        break;
    }
    // an ID registered twice keeps the first counter; the second one is still shown
    s_mapCounter.insert(CounterMap::value_type(dwID, pCounter));
    ShowCounter(dwID, pszName, pCounter);
}

bool __cdecl MonitorGraph_ReadNetEngineCounter(MONITOR_COUNTER* pCounter)
{
    IBSNet* pNet = g_pBSNet;
    if (!pNet)
        return false;

    // the original passes a 0x78-byte buffer
    union
    {
        NETENGINE_STATISTICS    s;
        BYTE                    ab[0x78];
    } stats;
    memset(&stats, 0, sizeof(stats));

    DWORD dwValue;
    switch (pCounter->dwID)
    {
    case MONITOR_COUNTER_MSG:
        pNet->GetStatistics(BSNET_STAT_MSG_POOL, &stats.s);
        dwValue = stats.s.dwMsgUsed;
#ifdef JMX_FRAMEWORK_2011
        {
            // AgentServer 0x4367e0: the message pool is dumped once the trigger count of
            // messages is in use, at most once per elapse time.
            pCounter->fValue = (float)dwValue;
            DWORD dwTick = GetTickCount();
            if (g_nMsgCountOfDumpTrigger
                && (double)g_nMsgCountOfDumpTrigger <= (double)pCounter->fValue
                && dwTick - s_dwLastMsgDumpTick > g_dwMsgDumpTriggerElapseTick)
            {
                MonitorGraph_DumpMsgPool(pNet);
                s_dwLastMsgDumpTick = dwTick;
            }
            return true;
        }
#else
        break;
#endif
    case MONITOR_COUNTER_SESSION:
        pNet->GetStatistics(BSNET_STAT_SESSIONS, &stats.s);
        dwValue = stats.s.dwSessionUsed;
        break;
    case MONITOR_COUNTER_SOCK_TCP:
        pNet->GetStatistics(BSNET_STAT_SOCKET_POOL, &stats.s);
        dwValue = stats.s.dwSocketUsed;
        break;
    case MONITOR_COUNTER_CLASS_LINK:
        pNet->GetStatistics(BSNET_STAT_SESSION_LIST, &stats.s);
        dwValue = stats.s.dwLinkedSessions;
        break;
    case MONITOR_COUNTER_ACCEPT:
        pNet->GetStatistics(BSNET_STAT_ACCEPT, &stats.s);
        dwValue = stats.s.dwPendingAccepts;
        break;
    case MONITOR_COUNTER_USED_FILE:
        pNet->GetStatistics(BSNET_STAT_FILES, &stats.s);
        dwValue = stats.s.dwFileUsers;
        break;
    case MONITOR_COUNTER_CACHED_FILE:
        pNet->GetStatistics(BSNET_STAT_FILES, &stats.s);
        dwValue = stats.s.dwOpenFiles;
        break;
    case MONITOR_COUNTER_MASSIVE_MSG:
        {
            DWORD dwTotal;
            DWORD dwFree;
            ServerFramework::g_MassiveMsgPool.GetStats(dwTotal, dwValue, dwFree);
        }
        break;
    case MONITOR_COUNTER_OVERLAP:
        {
            DWORD dwFirst;
            DWORD dwThird;
            IdPool_GetUsageCounters(&dwFirst, &dwValue, &dwThird);
        }
        break;
    default:
        return true;
    }
    pCounter->fValue = (float)dwValue;
    return true;
}
