#include "SR_ShardManager/MainProcess.h"

#include <direct.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "BSLib/Util/StringUtil.h"
#include "BSNet/IBSNet.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_ShardManager/OverlappedJobMgr.h"
#include "SR_ShardManager/PartyManager.h"
#include "SR_ShardManager/Vote.h"
#include "SR_ShardManager/GameWorld.h"
#include "SR_ShardManager/ServerEventMgr.h"
#include "SR_ShardManager/SiegeFortress.h"
#include "SR_ShardManager/AssociationReputation.h"
#include "SR_ShardManager/ShardSchedule.h"
#include "SR_ShardManager/Guild.h"
#include "SR_ShardManager/CgiCallForMuiltiFarmMgr.h"
#include "SR_ShardManager/OneByOneProcessor.h"

using namespace ServerFramework;

extern IBSNet* g_pBSNet;

BS_IMPLEMENT_DYNCREATE(CMainProcess, &CServerProcessMain::classCServerProcessMain)

std::map<WORD, int> g_mapGameServerIndex;

// 0x85889C: last time the exception filter let a fault through without a dump.
static DWORD s_dwLastExceptionTick;

// ---------------------------------------------------------------------------------------------
// Helpers

HRESULT StringCchPrintfA_wrap(char* pszDest, size_t cchDest, const char* pszFormat, ...)
{
    va_list args;
    va_start(args, pszFormat);
    if (cchDest > 0x7FFFFFFF || !cchDest)
        return E_INVALIDARG;
    HRESULT hr = S_OK;
    size_t cchMax = cchDest - 1;
    int n = _vsnprintf_s(pszDest, cchDest, cchMax, pszFormat, args);
    if (n < 0 || (size_t)n > cchMax)
    {
        pszDest[cchMax] = 0;
        hr = (HRESULT)0x8007007A;     // STRSAFE_E_INSUFFICIENT_BUFFER
    }
    else if ((size_t)n == cchMax)
    {
        pszDest[cchMax] = 0;
    }
    va_end(args);
    return hr;
}

bool Util_StrContainsAtSign(const std::string& str)
{
    const char* p = str.c_str();
    while (*p)
    {
        if (*p == '@')
            return true;
        p = BSCharNext(p);
    }
    return false;
}

LONG CMainProcess::ExceptionFilter(EXCEPTION_POINTERS* pInfo)
{
    // A dump is written at most once in 10 s (the original throttles the other way round: only a
    // fault within 10 s of the last one let through is dumped).
    if (GetTickCount() - s_dwLastExceptionTick > 10000)
    {
        s_dwLastExceptionTick = GetTickCount();
        return BSDebugWriteMiniDump(pInfo);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

// Every original caller reads with CMsg::ReadStdString (0x403c40 = CMsg::operator>>: a pop-back
// message asserts and reads nothing, a length past the end is cut to the unread size).
void Msg_ReadString(CMsg* pMsg, std::string& str)
{
    *pMsg >> str;
}

// The original callers write with CMsg::WriteString (0x403e90, lstrlenA) or CMsg::WriteString_2
// (0x41b420, the std::string overload): both cut a string that does not fit the buffer.
void Msg_WriteString(CMsg* pMsg, const char* psz)
{
    *pMsg << psz;
}

void CMainProcess::CollectGameServerIDs()
{
    g_mapGameServerIndex.clear();
    std::map<WORD, int> mapID;
    for (ServerBodyList::iterator it = g_pServerBodyList->begin();
         it != g_pServerBodyList->end(); ++it)
    {
        SERVER_BODY* pBody = *it;
        if (CompareNoCase(pBody->pModule->szName, "SR_GameServer") == CSTR_EQUAL)
            mapID.insert(std::make_pair(pBody->wID, 0));
    }
    int nIndex = 1;
    for (std::map<WORD, int>::iterator it = mapID.begin(); it != mapID.end(); ++it, ++nIndex)
        g_mapGameServerIndex.insert(std::make_pair(it->first, nIndex));
}

WORD CMainProcess::GetGameServerIDByIndex(BYTE byIndex)
{
    BYTE n = 1;
    for (std::map<WORD, int>::iterator it = g_mapGameServerIndex.begin();
         it != g_mapGameServerIndex.end(); ++it, ++n)
    {
        if (n == byIndex)
            return it->first;
    }
    return (WORD)-1;
}

// ---------------------------------------------------------------------------------------------
// Construction

CMainProcess::CMainProcess()
{
    m_pMainTask = NULL;
    m_pOverlapProcessTask = NULL;
    m_pCrestUploaderTask = NULL;
    m_dwLoopTick = 0;
    m_dwPlayTimeTick = 0;
    m_ShardInfo.dwOsTimeChangeState = 1;
}

CMainProcess::~CMainProcess()
{
}

// ---------------------------------------------------------------------------------------------
// Message loop

DWORD CMainProcess::Run(volatile LONG* pbStop, INT_PTR nIndex)
{
    if (*pbStop)
        return 0;
    DWORD dwLastTick = GetTickCount();
    m_dwLoopTick = dwLastTick;
    CTask* pTask = (CTask*)m_pOwner;
    while (!*pbStop)
    {
        // Every pass is one structured exception scope (scope table 0x837660, filter 0x40d790,
        // handler 0x40d967): a fault is logged and the next pass starts.
        volatile BOOL bQuit = FALSE;
        __try
        {
            CMsg* pMsg = NULL;
            DWORD dwStart = GetTickCount();
            // CMainProcess_CallLogger_vf8 (0x40b3f0): the queue size, asserted queue.
            if (!pTask->m_pQueue)
                BSAssertFail();
            LONG nCount = pTask->m_pQueue->GetSize();
            if (nCount)
            {
                for (LONG i = 0; i < nCount; ++i)
                {
                    if (pTask->m_pQueue->Pop(&pMsg, 1, FALSE) != 1)
                    {
                        LogPrintf(0x2000000, "Msg Que of MainProc return FALSE. now thread "
                                             "will be terminated");
                        bQuit = TRUE;
                        break;
                    }
                    if (pMsg)
                    {
                        if (!nIndex)
                            BSAssertFail();
                        pMsg->m_pOwner = (void*)nIndex;
                        Dispatch(pMsg, 0, 0, NULL);
                        CheckMsgFullyConsumed(pMsg);
                        g_pBSNet->ReleaseMsg(pMsg);
                        if (GetTickCount() - dwStart >= 5000)
                            break;
                    }
                }
            }
            else
            {
                Sleep(1);
            }
            if (!bQuit)
            {
                DWORD dwNow = GetTickCount();
                m_dwLoopTick = dwNow;
                DWORD dwElapsed = dwNow - dwLastTick;
                dwLastTick = dwNow;
                OnTickScheduler(dwElapsed);
            }
        }
        __except (ExceptionFilter(GetExceptionInformation()))
        {
            LogPrintf(0x2000000, "Exception occurred in Shard Update");
        }
        if (bQuit)
            break;
    }
    LogPrintf(0x2000000, "MainProcess Thread END!");
    return 0;
}

void CMainProcess::OnTickScheduler(DWORD dwElapsed)
{
    m_Timers.Tick(dwElapsed);
    if (CShard_ScheduleManager::IsServerBodyReady() == 1)
    {
        if (g_ShardScheduleManager.m_bRunning)
        {
            g_ShardScheduleManager.ProcessDueEvents();
        }
        else
        {
            CShard_ScheduleManager::LoadFromDB();
            g_ShardScheduleManager.RebuildEventList();
        }
    }
    g_ShardScheduleExecutor.TickAllJobs();
    if (m_ShardInfo.bServerEventSystem == 1)
    {
        if (!g_pServerEventMgr)
            BSAssertFail();
        g_pServerEventMgr->Run();
    }
}

// ---------------------------------------------------------------------------------------------
// Handler table (vf06 0x40d190)

struct MAIN_PROCESS_HANDLER
{
    WORD                                                    wOpcode;
    void (CMainProcess::*pfn)(CMsg*, DWORD, DWORD_PTR, CMassiveMsg*);
};

#define MP_HANDLER(op, fn) { op, &CMainProcess::fn }
#define MP_IGNORED(op) { op, NULL }

// In registration order; NULL registers CServerProcessMain::OnMsg_2002 (ignored answers).
static const MAIN_PROCESS_HANDLER g_aMainProcessHandler[] =
{
    MP_HANDLER(0x6204, OnMsg_6204),
    MP_HANDLER(0x6205, OnMsg_6205),
    MP_HANDLER(0xA207, OnMsg_A207),
    MP_HANDLER(0xA20C, OnMsg_A20C),
    MP_IGNORED(0xA20E),
    MP_IGNORED(0xA20F),
    MP_IGNORED(0xA210),
    MP_HANDLER(0xA318, OnMsg_A318),
    MP_HANDLER(0x6317, OnMsg_6317),
    MP_HANDLER(0x7001, OnMsg_7001),
    MP_HANDLER(0x7005, OnMsg_7005),
    MP_HANDLER(0xB002, OnMsg_B002),
    MP_HANDLER(0xB003, OnMsg_B003),
    MP_HANDLER(0xB004, OnMsg_B004),
    MP_HANDLER(0x7007, OnMsg_7007),
    MP_HANDLER(0x7866, OnMsg_7866),
    MP_HANDLER(0x3864, OnMsg_3864),
    MP_HANDLER(0x78F7, OnMsg_78F7),
    MP_HANDLER(0x7B06, OnMsg_7B06),
    MP_HANDLER(0x7908, OnMsg_7908),
    MP_HANDLER(0x7C10, OnMsg_7C10),
    MP_HANDLER(0x7C14, OnMsg_7C14),
    MP_HANDLER(0x7C16, OnMsg_7C16),
    MP_HANDLER(0x7C80, OnMsg_7C80),
    MP_HANDLER(0x7C81, OnMsg_7C81),
    MP_HANDLER(0x7C84, OnMsg_7C84),
    MP_HANDLER(0xBC85, OnMsg_Ignore),
    MP_HANDLER(0x7832, OnMsg_3833),
    MP_HANDLER(0x3833, OnMsg_3833),
    MP_HANDLER(0x78FE, OnMsg_78FE),
    MP_HANDLER(0x7808, OnMsg_7808),
    MP_HANDLER(0xB80B, OnMsg_B80B),
    MP_HANDLER(0x4001, OnMsg_4001),
    MP_HANDLER(0x4010, OnMsg_4010),
    MP_HANDLER(0x400E, OnMsg_400E),
    MP_HANDLER(0x401F, OnMsg_401F),
    MP_HANDLER(0x4002, OnMsg_4002),
    MP_HANDLER(0x4004, OnMsg_4004),
    MP_HANDLER(0x4005, OnMsg_4005),
    MP_HANDLER(0x4007, OnMsg_4007),
    MP_HANDLER(0x4008, OnMsg_4008),
    MP_HANDLER(0x4009, OnMsg_4009),
    MP_HANDLER(0x400A, OnMsg_400A),
    MP_HANDLER(0x400C, OnMsg_400C),
    MP_HANDLER(0x7C00, OnMsg_7C00),
    MP_HANDLER(0xBC00, OnMsg_BC00),
    MP_HANDLER(0x380E, OnMsg_380E),
    MP_HANDLER(0x6A00, OnMsg_6A00),
    MP_HANDLER(0xA900, OnMsg_A900),
    MP_HANDLER(0x6903, OnMsg_6903),
    MP_HANDLER(0x6904, OnMsg_6904),
    MP_IGNORED(0xA904),
    MP_IGNORED(0xA313),
    MP_HANDLER(0x7450, OnMsg_7450),
    MP_HANDLER(0x711B, OnMsg_711B),
    MP_HANDLER(0xB11C, OnMsg_B11C),
    MP_HANDLER(0xA31A, OnMsg_A31A),
    MP_HANDLER(0x3167, OnMsg_3167),
    MP_HANDLER(0x231F, OnMsg_231F),
    MP_HANDLER(0x385F, OnMsg_385F),
    MP_HANDLER(0x34BB, OnMsg_34BB),
    MP_HANDLER(0x74B0, OnMsg_74B0),
    MP_HANDLER(0xB4B7, OnMsg_B4B7),
    MP_HANDLER(0x74D0, OnMsg_74D0),
    MP_HANDLER(0xB4D1, OnMsg_B4D1),
    MP_HANDLER(0x4014, OnMsg_4014),
    MP_HANDLER(0x74DB, OnMsg_74DB),
    MP_HANDLER(0x7CDC, OnMsg_7CDC),
    MP_HANDLER(0x7CE6, OnMsg_7CE6),
    MP_HANDLER(0x3CF1, OnMsg_3CF1),
    MP_HANDLER(0x4018, OnMsg_4018),
    MP_HANDLER(0x4019, OnMsg_4019),
    MP_HANDLER(0x401A, OnMsg_401A),
    MP_HANDLER(0x401B, OnMsg_401B),
    MP_HANDLER(0x4021, OnMsg_4021),
    MP_HANDLER(0x4022, OnMsg_4022),
    MP_HANDLER(0x4023, OnMsg_4023),
    MP_HANDLER(0x3D02, OnMsg_3D02),
    MP_HANDLER(0x3510, OnMsg_3510),
    MP_HANDLER(0x4020, OnMsg_4020),
};

void CMainProcess::InitMsgHandlers()
{
    CServerProcessMain::InitMsgHandlers();
    for (size_t i = 0; i < sizeof(g_aMainProcessHandler) / sizeof(g_aMainProcessHandler[0]);
         ++i)
    {
        const MAIN_PROCESS_HANDLER& h = g_aMainProcessHandler[i];
        if (h.pfn)
            RegisterHandler(h.wOpcode, h.pfn);
        else
            RegisterHandler(h.wOpcode, &CServerProcessMain::OnMsg_2002);
    }
}

void CMainProcess::OnMsg_Ignore(CMsg*, DWORD, DWORD_PTR, CMassiveMsg*)
{
}

// ---------------------------------------------------------------------------------------------
// Framework hooks

void CMainProcess::OnUnhandledMsg(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    if (ServerCordMap_FindBySession(pMsg->m_dwSessionID))
    {
        LogPrintf(0x1000000, "Unhandled msg detected from server! msg_id 0x%x",
                  pMsg->GetOpcode());
        pMsg->SkipRemaining();
        return;
    }
    DWORD dwJID = 0;
    pMsg->m_bReadForward = 0;
    pMsg->Read(dwJID);
    pMsg->m_bReadForward = 1;
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (pUser)
    {
        LogPrintf(0x2000001,
                  "unknown packet sender detected!!! will be disconnected (account_id: %s)",
                  pUser->m_LoginInfo.strAccountID.c_str());
        DisconnectUser(dwJID, 0xFF);
        pMsg->SkipRemaining();
    }
    else
    {
        LogPrintf(0x2000001, "unknown packet sender detected!!! but can't find target... ");
        pMsg->SkipRemaining();
    }
}

void CMainProcess::OnCordClosed(SERVER_CORD* pCord, SERVER_BODY* pPeer)
{
    GetSingleton_CClientManager()->OnServerDisconnected(pCord, pPeer);
}

void CMainProcess::OnRelayFailed(WORD wOpcode, DWORD_PTR dwContext)
{
    // The opcode tree of vf17 (0x40f670): 0x620E..0x6210 (jump table 0x40f878) and 0x6207 return
    // quietly, 0x620B / 0x620D assert.
    if (wOpcode > 0x6313)
    {
        if (wOpcode > 0x7483)
        {
            if (wOpcode > 0x7C85)
            {
                if (wOpcode == SHARD_MSG_MENTOR_EXP_BUFF_ACK)
                {
                    LogPrintf(0x1000000, "Relay SR_MENTOR_ACTIVATE_EXP_BUFF_ACK failed!!");
                    return;
                }
            }
            else
            {
                if (wOpcode == SHARD_MSG_MENTOR_EXP_BUFF)
                {
                    LogPrintf(0x1000000, "Relay SR_MENTOR_ACTIVATE_MENTOR_EXP_BUFF_REQ failed!!");
                    return;
                }
                if ((unsigned)wOpcode - 0x7802 <= 2)
                {
                    DisconnectUser((DWORD)dwContext, 0xFF);
                    return;
                }
            }
        }
        else
        {
            if (wOpcode == 0x7483)
            {
                LogPrintf(0x1000000, "Relay SR_MENTOR_ACTIVATE_EXP_BUFF_REQ failed!!");
                return;
            }
            if (wOpcode > 0x6900)
            {
                if (wOpcode == 0x6904)
                {
                    LogPrintf(0x1000000,
                              "Relay Billing Inform UserData Req to division manager failed!!");
                    return;
                }
            }
            else
            {
                switch (wOpcode)
                {
                case 0x6900:
                    LogPrintf(0x1000000, "Relay Billing Start Req to division manager failed!!");
                    return;
                case 0x6318:
                    LogPrintf(0x1000000, "Relay Punishment Req to division manager failed!!");
                    return;
                case 0x631A:
                    {
                        // The silk query failed: 0xB91F {DWORD 1, BYTE 0xA1, the key of the
                        // job} to the one-by-one processor.
                        CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
                        pReply->SetOpcode(0xB91F);
                        DWORD dwOne = 1;
                        BYTE byError = 0xA1;
                        pReply->WriteBytes(&dwOne, 4);
                        pReply->WriteBytes(&byError, 1);
                        pReply->WriteBytes(&((const _JOB_DATA*)dwContext)->m_qwKey, 8);
                        COneByOneProcessor::PostMsg(pReply);
                        return;
                    }
                }
            }
        }
        BSAssertFail();
        return;
    }
    if (wOpcode == 0x6313)
    {
        LogPrintf(0x1000000, "Relay GM Command Log Req to division manager failed!!");
        return;
    }
    if (wOpcode > 0x620B)
    {
        switch (wOpcode)
        {
        case 0x620C:
            LogPrintf(0x1000000, "failed to relay user Info. to global manager!!");
            return;
        case 0x620E:
        case 0x620F:
        case 0x6210:
            return;
        default:
            BSAssertFail();
            return;
        }
    }
    if (wOpcode == 0x620B)
    {
        BSAssertFail();
        return;
    }
    if (wOpcode == 0x2320)
    {
        LogPrintf(0x1000000, "Relay FRAMEWORKMSG_START_PLAYTIME_INGAME_NOTIFY failed!!");
        return;
    }
    if (wOpcode != 0x3122)
    {
        if (wOpcode == SHARD_MSG_SWITCH_SESSION_REQ)
            return;
        BSAssertFail();
        return;
    }
    LogPrintf(0x1000000, "Relay SR_PLAYTIME_FOR_METER_RATE_EXP_LIMIT_NOTIFY failed!!");
}

// ---------------------------------------------------------------------------------------------
// Timers

void CMainProcess::TickUserTimeouts()
{
    m_ClientManager.TickUserTimeouts();
}

void CMainProcess::TickVoteManager()
{
    if (!g_pVoteManager)
        BSAssertFail();
    g_pVoteManager->Update();
}

void CMainProcess::TickOverlappedJobMgr()
{
    if (!g_pOverlappedJobMgr)
        BSAssertFail();
    g_pOverlappedJobMgr->Tick();
}

void CMainProcess::TickPartyMatchExpiry()
{
    if (!g_pPartyManager)
        BSAssertFail();
    g_pPartyManager->ExpireMatchEntries();
}

void CMainProcess::TickGuildWarTimeouts()
{
    if (!g_pGuildManager)
        BSAssertFail();
    g_pGuildManager->CheckGuildWarTimeouts();
}

void CMainProcess::BroadcastGuildWarState()
{
    if (!g_pGuildManager)
        BSAssertFail();
    CGuildManager::BroadcastGuildWarState();
}

void CMainProcess::TickGameWorldMgr()
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->TickAll();
}

void CMainProcess::FlushAssociationReputation()
{
    if (!g_pAssociationReputationMgr)
        BSAssertFail();
    g_pAssociationReputationMgr->FlushIfChanged();
}

void CMainProcess::SyncServerEventRewardProgress()
{
    if (!g_pServerEventMgr)
        BSAssertFail();
    g_pServerEventMgr->SendRewardProgressSync();
}

void CMainProcess::OnTickUserPlayTime()
{
    DWORD dwNow = GetTickCount();
    GetSingleton_CClientManager()->AddPlayTime((BYTE)((dwNow - m_dwPlayTimeTick) / 1000));
    m_dwPlayTimeTick = GetTickCount();
}

// ---------------------------------------------------------------------------------------------
// Start-up

// Reads a 0/1 option ("1" or more is on).
static BYTE ReadFlagOption(const char* pszKey)
{
    const char* pszValue = ServerConfig_GetValue(pszKey);
    if (pszValue)
        return atol(pszValue) >= 1;
    return 0;
}

void CMainProcess::LoadLocaleConfig()
{
    sShardInfo& info = m_ShardInfo;
    info.bTeenage = 0;
    info.nLocale = SHARD_LOCALE_NONE;
    info.b05 = 0;

    const char* pszValue = ServerConfig_GetValue("VIOLANCE_RESTRICT");
    if (pszValue && CompareNoCase(pszValue, "TEENAGE") == CSTR_EQUAL)
    {
        info.bTeenage = 1;
        LogPrintf(0x2000000, "It is applied VIOLANCE_RESTRICT TEENAGE");
    }

    pszValue = ServerConfig_GetValue("LOCALE");
    if (pszValue)
    {
        if (CompareNoCase(pszValue, "LOCALE_KOREA") == CSTR_EQUAL)
        {
            info.nLocale = SHARD_LOCALE_KOREA;
            LogPrintf(0x2000000, "Locale: KOREA");
        }
        else if (CompareNoCase(pszValue, "LOCALE_CHINA") == CSTR_EQUAL)
        {
            info.nLocale = SHARD_LOCALE_CHINA;
            LogPrintf(0x2000000, "Locale: China");
        }
        else if (CompareNoCase(pszValue, "LOCALE_TAIWAN") == CSTR_EQUAL)
        {
            info.nLocale = SHARD_LOCALE_TAIWAN;
            LogPrintf(0x2000000, "Locale: Taiwan");
        }
        else if (!Util_StrCmpNoCase(pszValue, "LOCALE_JAPAN"))
        {
            info.nLocale = SHARD_LOCALE_JAPAN;
            LogPrintf(0x2000000, "Locale: Japan");
        }
        else if (!Util_StrCmpNoCase(pszValue, "LOCALE_VIETNAM"))
        {
            info.nLocale = SHARD_LOCALE_VIETNAM;
            LogPrintf(0x2000000, "Locale: Vietnam");
        }
        else if (!Util_StrCmpNoCase(pszValue, "LOCALE_ENGLISH"))
        {
            info.nLocale = SHARD_LOCALE_ENGLISH;
            LogPrintf(0x2000000, "Locale: English");
        }
        else
        {
            LogPrintf(0x2000000, "Locale: Unknown: %s", pszValue);
        }
    }
    else
    {
        LogPrintf(0x2000000, "There is no locale info !!! is it ok?");
    }

    pszValue = ServerConfig_GetValue("CREST_FTP_URL");
    if (pszValue)
    {
        info.strCrestFtpUrl.assign(pszValue, strlen(pszValue));
        LogPrintf(0x1000000, "CrestFtpUrl: guild/alliance crest ftp url was set");
    }
    else
    {
        LogPrintf(0x2000000, "There is no guild crest ftp url info !!! is it ok?");
    }

    pszValue = ServerConfig_GetValue("BILLING_SERVER_URL");
    if (pszValue)
    {
        info.strBillingServerUrl.assign(pszValue, strlen(pszValue));
        LogPrintf(0x1000000, "Billing Server was set");
    }
    else
    {
        LogPrintf(0x2000000, "There is no billing server url info !!! is it ok?");
    }

    pszValue = ServerConfig_GetValue("HourForMeterRateLevelFirst");
    if (pszValue)
        info.byMeterRateFirstHour = (BYTE)atol(pszValue);
    pszValue = ServerConfig_GetValue("HourForMeterRateLevelSecond");
    if (pszValue)
        info.byMeterRateSecondHour = (BYTE)atol(pszValue);
    BYTE byFirst = info.byMeterRateFirstHour;
    BYTE bySecond = info.byMeterRateSecondHour;
    BYTE* pMeterRate = MeterRateConfig_GetStatic();
    if (byFirst && bySecond && byFirst < 24 && bySecond < 24 && byFirst < bySecond)
    {
        pMeterRate[0] = byFirst;
        pMeterRate[1] = bySecond;
        LogPrintf(0x1000000, "Meter Rate Sytem's FirstHour: %d SecondHour: %d",
                  info.byMeterRateFirstHour, info.byMeterRateSecondHour);
    }
    else
    {
        info.byMeterRateFirstHour = 3;
        info.byMeterRateSecondHour = 5;
        pMeterRate = MeterRateConfig_GetStatic();
        pMeterRate[0] = 3;
        pMeterRate[1] = 5;
        LogPrintf(0x1000000, "Meter Rate Sytem's FirstHour: default(3) SecondHour: default(5)");
    }

    pszValue = ServerConfig_GetValue("OsTimeChangeState");
    if (pszValue)
    {
        info.dwOsTimeChangeState = atol(pszValue);
        LogPrintf(0x1000000,
                  "Scheduler : Os Time Change ( By SMC - SR_Scheduler ) is possible !! ");
    }
    else
    {
        LogPrintf(0x1000000,
                  "Scheduler : Os Time Change ( By SMC - SR_Scheduler ) is Impossible !!");
    }

    pszValue = ServerConfig_GetValue("FlagEvent");
    if (pszValue)
    {
        info.bFlagEvent = atol(pszValue) >= 1;
        LogPrintf(0x1000000, "Flag event: %s", info.bFlagEvent ? "on" : "off");
    }
    else
    {
        info.bFlagEvent = FALSE;
        LogPrintf(0x1000000, "Flag event: off");
    }

    info.wBattleArenaFlags = 0;
    info.bBattleArenaRandom = ReadFlagOption("BattleArenaRandom");
    if (info.bBattleArenaRandom)
        info.wBattleArenaFlags |= 1;
    info.bBattleArenaParty = ReadFlagOption("BattleArenaParty");
    if (info.bBattleArenaParty)
        info.wBattleArenaFlags |= 2;
    info.bBattleArenaGuild = ReadFlagOption("BattleArenaGuild");
    if (info.bBattleArenaGuild)
        info.wBattleArenaFlags |= 4;
    info.bBattleArenaJob = ReadFlagOption("BattleArenaJob");
    if (info.bBattleArenaJob)
        info.wBattleArenaFlags |= 8;
    info.bArenaMatchOccupy = ReadFlagOption("ArenaMatchOccupy");
    info.bArenaMatchPoint = ReadFlagOption("ArenaMatchPoint");
    info.bArenaMatchFlag = ReadFlagOption("ArenaMatchFlag");

    pszValue = ServerConfig_GetValue("SERVER_EVENT_SYSTEM");
    if (pszValue && CompareNoCase(pszValue, "ON") == CSTR_EQUAL)
    {
        info.bServerEventSystem = 1;
        LogPrintf(0x1000000, "Enable ServerEventSystem");
    }
    else
    {
        info.bServerEventSystem = 0;
        LogPrintf(0x1000000, "Disable ServerEventSystem");
    }

    pszValue = ServerConfig_GetValue("EnableScheduleJobLogFatal");
    if (pszValue)
        g_ShardScheduleExecutor.m_bVerboseLog = atol(pszValue) >= 1;

    if (info.nLocale != SHARD_LOCALE_NONE)
    {
        CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
        pMsg->SetOpcode(SHARD_MSG_SHARD_INFO);
        info.Write(pMsg);
        BroadcastToAllGameServers(pMsg);
    }
}

void CMainProcess::InitGameWorld()
{
    LoadLocaleConfig();
    if (!g_pCgiCallForMuiltiFarmMgr)
        BSAssertFail();
    g_pCgiCallForMuiltiFarmMgr->m_strBaseURL = m_ShardInfo.strBillingServerUrl.c_str();
    if (!g_pBSNet->StartProactorWorkers(SHARD_TASK_MULTIFARM_BILLING, 1, -1, 0, 0, NULL))
        return;
    CollectGameServerIDs();
    // GetTickCount_wrap (0x657150): the tick of the climate updates starts now.
    g_dwClimateTick = GetTickCount();

    CReferenceData::RefClimateMap& mapClimate = CReferenceData::GetInstance()->m_mapClimate;
    size_t nCount = mapClimate.size();
    CReferenceData::RefClimateMap::iterator itClimate = mapClimate.begin();
    for (size_t i = 0; i < nCount; ++i, ++itClimate)
        m_ClimateManager.AddClimate(itClimate->second);

    m_Timers.Add(5000, this, &CMainProcess::TickUserTimeouts);
    m_Timers.Add(10000, this, &CMainProcess::TickClimate);
    m_Timers.Add(10000, this, &CMainProcess::TickVoteManager);
    m_Timers.Add(1000, this, &CMainProcess::TickGuildWarTimeouts);
    m_Timers.Add(60000, this, &CMainProcess::BroadcastGuildWarState);
    m_Timers.Add(1000, this, &CMainProcess::TickOverlappedJobMgr);
    m_Timers.Add(10000, this, &CMainProcess::TickGameWorldMgr);
    m_Timers.Add(60000, this, &CMainProcess::TickPartyMatchExpiry);
    m_Timers.Add(10000, this, &CMainProcess::FlushAssociationReputation);
    m_dwPlayTimeTick = GetTickCount();
    m_Timers.Add(60000, this, &CMainProcess::OnTickUserPlayTime);
    if (m_ShardInfo.bServerEventSystem == 1)
    {
        m_Timers.Add(300000, this, &CMainProcess::TickServerEventMgr);
        m_Timers.Add(10000, this, &CMainProcess::SyncServerEventRewardProgress);
    }

    int nLanguage;
    switch (m_ShardInfo.nLocale)
    {
    case SHARD_LOCALE_KOREA:
        nLanguage = 0;
        break;
    case SHARD_LOCALE_CHINA:
        nLanguage = 1;
        break;
    case SHARD_LOCALE_TAIWAN:
        nLanguage = 2;
        break;
    case SHARD_LOCALE_JAPAN:
        nLanguage = 3;
        break;
    case SHARD_LOCALE_VIETNAM:
        nLanguage = 5;
        break;
    case SHARD_LOCALE_ENGLISH:
        nLanguage = 4;
        break;
    default:
        BSMessageBoxPrintf("Can't find associated locale setting from config!!![%d]",
                     m_ShardInfo.nLocale);
        nLanguage = 4;
        break;
    }
    m_StringCheck.m_nLanguage = nLanguage;

    char szDir[512];
    memset(szDir, 0, sizeof(szDir));
    _getcwd(szDir, 512);
    std::string strFile;
    strFile.assign(szDir, strlen(szDir));
    strFile.append("\\AbuseFilter.txt", 16);
    if (!m_StringCheck.LoadFromFile(strFile.c_str()))
    {
        BSMessageBoxPrintf("Can't find AbuseFilter.txt !!!");
        return;
    }

    if (!g_pSiegeFortressMgr)
        BSAssertFail();
    if (!g_pSiegeFortressMgr->Initialize())
    {
        LogPrintf(0x2000000, "Failed To Initialize Siege Fortress Manager!");
        return;
    }

    if (m_ShardInfo.bServerEventSystem == 1)
    {
        if (!g_pServerEventMgr)
            BSAssertFail();
        if (!g_pServerEventMgr->LoadFromDB())
        {
            LogPrintf(0x2000001, "Failed to initialize server event manager!");
            return;
        }
    }

    g_ShardScheduleExecutor.CreateJobList();
    CShard_ScheduleExecutor::RegisterDefaultJobs();

    char szSql[0xC00];
    if (StringCchPrintfA_wrap(szSql, 0xC00, "{?=CALL _ExistsServiceOffRentItem}"))
    {
        BSAssertFail();
        return;
    }
    __int64 nResult = 0;
    int nRet = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(),
                                                    6, szSql, 3, &nResult);
    if ((nRet & ~1) != 0 && nRet != 100)
    {
        BSAssertFail();
        LogPrintf(0x2000000, "CALL _ExistsServiceOffRentItem Failed!!");
        return;
    }
    if ((int)nResult < 0)
    {
        BSMessageBoxPrintf("Exists 'RentItem' on service turn off!! Item Service is wrong!!");
        return;
    }
}

// ---------------------------------------------------------------------------------------------
// Server body helpers (SM_main4)

// CMainProcess_GetServerBodyIDIfGameServer (0x40dea0, CClientManager::OnPrepareUser): the ID of
// the body at the other end of the session's cord when that body is running (state 5), else 0.
WORD CMainProcess::GetServerBodyIDIfGameServer(DWORD dwSessionID)
{
    SERVER_CORD* pCord = ServerCordMap_FindBySession(dwSessionID);
    if (!pCord)
        return 0;
    SERVER_BODY* pBody = pCord->FindPeerOfSelf();
    if (!pBody || pBody->nState != 5)
        return 0;
    return pBody->wID;
}

// CMainProcess_GetServerBodyField13 (0x40ded0, sUserLoginInfo::BindServerBody): the session of
// the cord that routes to the running (state 5) body wBodyID, 0 otherwise. The body lookup is
// ServerBodyInfo_Find (0x689bd0).
DWORD CMainProcess::GetBodySession(WORD wBodyID)
{
    SERVER_BODY* pBody = ServerBodyInfo_Find(wBodyID);
    if (!pBody || pBody->nState != 5)
        return 0;
    SERVER_CORD* pCord = ServerBody_Find(wBodyID);
    if (!pCord)
        return 0;
    return pCord->dwSessionID;
}

