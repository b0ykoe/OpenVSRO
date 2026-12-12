#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/EventArg.h"             // CGameWorldMgr
#include "SR_GameServer/SiegeFortressMgr.h"

#include <stdlib.h>
#include <time.h>

#include "BSNet/IBSNet.h"
#include "BSNet/Msg.h"
#include "ServerCommon/CgiCallForMuiltiFarmMgr.h"   // CCgiCallForMuiltiFarmMgr::SetBaseURL
#include "ServerFramework/CertArch.h"
#include "ServerFramework/OverlapJob.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorld.h"
#include "SR_GameServer/ServerEvent_Middleman.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/OpenMarketMgr.h"
#include "SR_GameServer/WorldLayerObjContainer.h"
#include "SR_GameServer/Game.h"

using namespace ServerFramework;

extern IBSNet* g_pBSNet;

BS_IMPLEMENT_DYNCREATE(CMainProcess, &CServerProcessMain::classCServerProcessMain)

DWORD g_dwShardManagerSession;

// ---------------------------------------------------------------------------------------------
// Construction

CMainProcess::CMainProcess()
{
    m_pMainTask = NULL;
    m_dwLoopTick = 0;
    for (int i = 0; i < 7; ++i)
        m_apOverlapTask[i] = NULL;
}

CMainProcess::~CMainProcess()
{
    m_Lobby.Clear();
}

BOOL CMainProcess::InitGame()
{
    if (!PreInitGame())
        return FALSE;
    if (!m_Game.Initialize())
        return FALSE;
    GetSingleton_CGameWorldMgr()->RequestGameWorlds();
    return TRUE;
}

bool CMainProcess::PostJobToTask(COverlapJob_Local* pJob, CTask* pTask)
{
    if (!pJob)
        return false;
    // A job without a task goes back to its pool here, as one the task queue refuses does in
    // SendOverlapJob, so a false result never leaves the job to the caller (except an owner-less
    // job, which is asserted). The original leaves a job without a task to the caller, and the
    // callers' release after a refused push returns the job a second time.
    if (!pTask)
    {
        pJob->ReturnToPool();
        return false;
    }
    // Slot 9 of the game server's job classes.
    static_cast<AQ_Base*>(pJob)->OnPost();
    return SendOverlapJob(pJob, pTask);
}

// ---------------------------------------------------------------------------------------------
// Message loop

DWORD CMainProcess::Run(volatile LONG* pbStop, INT_PTR nIndex)
{
    srand(1);
    srand((unsigned)time(NULL));
    if (*pbStop == 1)
        return 0;
    DWORD dwLastTick = GetTickCount();
    GetTickCount();
    if (*pbStop)
        return 0;
    CTask* pTask = (CTask*)m_pOwner;
    do
    {
        CMsg* pMsg = NULL;
        DWORD dwStart = GetTickCount();
        if (!pTask->m_pQueue)
            BSAssertFail();
        LONG nCount = pTask->m_pQueue ? pTask->m_pQueue->GetSize() : 0;
        if (nCount > 0)
        {
            for (LONG i = 0; i < nCount; )
            {
                // A queue that fails ends the loop without a log.
                if (pTask->m_pQueue->Pop(&pMsg, 0, FALSE) != 1)
                    return 0;
                if (pMsg)
                {
                    if (!nIndex)
                        BSAssertFail();
                    pMsg->m_pOwner = (void*)nIndex;
                    Dispatch(pMsg, 0, 0, NULL);
                    if (pMsg->m_lRefCount == 1)
                        CheckMsgFullyConsumed(pMsg);
                    g_pBSNet->ReleaseMsg(pMsg);
                }
                if (GetTickCount() - dwStart >= 3000)
                    break;
                ++i;
            }
        }
        else
        {
            Sleep(1);
        }
        DWORD dwNow = GetTickCount();
        DWORD dwElapsed = dwNow - dwLastTick;
        m_dwLoopTick = dwNow;
        dwLastTick = dwNow;
        float fElapsed = (float)((double)dwElapsed / 1000.0);
        if (g_pSelfBody && (g_pSelfBody->nState == 5 || g_pSelfBody->nState == 4))
            m_Game.Update(fElapsed);
    }
    while (!*pbStop);
    return 0;
}

// ---------------------------------------------------------------------------------------------
// Handlers

struct MAIN_PROCESS_HANDLER
{
    WORD            wOpcode;
    PFN_MSG_HANDLER pfn;
};

#define GS_HANDLER(op, name) { 0x##op, static_cast<PFN_MSG_HANDLER>(&CMainProcess::name) }

// The registration order of vf06.
static const MAIN_PROCESS_HANDLER g_aMainProcessHandler[] =
{
    GS_HANDLER(6208, OnSwitchSessionReq),
    GS_HANDLER(7802, OnPrepareUserReq),
    GS_HANDLER(7803, OnEnterGameReq),
    GS_HANDLER(3012, OnReadyToPlay),
    GS_HANDLER(7804, OnLogoutReq),
    GS_HANDLER(3C06, OnShardInfo),
    GS_HANDLER(34B6, OnResetClientAck),
    GS_HANDLER(6903, OnBillingExtra),
    GS_HANDLER(3D02, OnRelayMsgToClient),
    GS_HANDLER(3510, OnOpenMarketSoldItemNotice),
};

#undef GS_HANDLER

void CMainProcess::InitMsgHandlers()
{
    CServerProcessMain::InitMsgHandlers();
    for (size_t i = 0; i < sizeof(g_aMainProcessHandler) / sizeof(g_aMainProcessHandler[0]);
         ++i)
    {
        RegisterHandler(g_aMainProcessHandler[i].wOpcode, g_aMainProcessHandler[i].pfn);
    }
}

void CMainProcess::OnUnhandledMsg(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    GetSingleton_CGame()->OnUnhandledMsg(pMsg);
}

// CMainProcess::OnCordEstablished (slot 41, sub_416E90): Game.cpp.

void CMainProcess::OnCordClosed(SERVER_CORD*, SERVER_BODY* pPeer)
{
    m_Game.OnCordClosed(pPeer);
}

void CMainProcess::OnServerBodyStateChanged(SERVER_BODY* pBody, int nOldState)
{
    if (pBody->pModule == CertModule_FindByName("SR_ShardManager"))
    {
        int nState = g_pSelfBody->nState;
        if ((nState == 5 || nState == 4) && pBody->nState == 4)
        {
            GetSingleton_CGameWorldMgr()->RequestGameWorlds();
        }
    }
    if (pBody->pModule != g_pSelfBody->pModule)
        return;
    if (pBody->nState == 5)
    {
        if (nOldState != 5)
        {
            GetSingleton_CGame()->OnGameServerUp(pBody->wID);
            GetSingleton_CMap();
            CMap::SetGameServerOnline(pBody->wID, TRUE);
        }
    }
    else if (nOldState == 5)
    {
        GetSingleton_CGame()->OnGameServerDown(pBody->wID);
        GetSingleton_CMap();
        CMap::SetGameServerOnline(pBody->wID, FALSE);
    }
}

// 0x402bf0 (body ID in esi): the session of the cord that routes to the running (state 5) body
// wBodyID, 0 otherwise.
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

// 0x6208 (agent): the client moved to another agent session; 1 when the lobby entry is in the
// prepared state with that session, otherwise 2 and the entry is removed.
void CMainProcess::OnSwitchSessionReq(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID;
    DWORD dwSession;
    pMsg->Read(dwJID);
    pMsg->Read(dwSession);
    BYTE byResult = 2;
    LobbyEntry* pEntry = m_Lobby.Find(dwJID);
    if (!pEntry)
    {
        LogPrintf(0x1000000, "Trying to switch session, Failed to find LobbyEntry! [JID: %d]",
                  dwJID);
        m_Lobby.Remove(dwJID);
    }
    else if (pEntry->m_nState != 1)
    {
        LogPrintf(0x1000000, "Trying to switch session, Invalid LOGIN sequence! [JID: %d]",
                  dwJID);
        m_Lobby.Remove(dwJID);
    }
    else if (pEntry->m_Info.dwClientID != dwSession)
    {
        LogPrintf(0x1000000, "Trying to switch session, Client <--> Agent SessionID is "
                             "different! [JID: %d]", dwJID);
        m_Lobby.Remove(dwJID);
    }
    else
    {
        byResult = 1;
    }
    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(GS_MSG_SWITCH_SESSION_ACK);
    pReply->WriteBytes(&byResult, 1);
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
}

// Answer of the shard manager's login steps: {DWORD JID, BYTE 2, WORD error}.
static CMsg* MainProcess_NewLoginError(WORD wOpcode, DWORD dwJID, WORD wError)
{
    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(wOpcode);
    BYTE byResult = 2;
    pReply->WriteBytes(&dwJID, 4);
    pReply->WriteBytes(&byResult, 1);
    pReply->WriteBytes(&wError, 2);
    return pReply;
}

// 0x7802 (shard manager): a player is prepared in the lobby; only errors are answered here.
void CMainProcess::OnPrepareUserReq(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    BYTE byMode = pMsg->ReadForwardOnly<BYTE>();
    WORD wResult = m_Lobby.OnPrepareUser(pMsg, byMode, dwRelayID, &dwJID);
    if (wResult == GS_LOGIN_OK)
        return;
    if (!dwJID)
        BSAssertFail();
    SendRelayReply(g_dwShardManagerSession, dwRelayID,
                   MainProcess_NewLoginError(GS_MSG_PREPARE_USER_ACK, dwJID, wResult));
}

// 0x34B6 (client): the reset of the client was acknowledged.
void CMainProcess::OnResetClientAck(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    if (m_Lobby.Find(dwJID))
        m_Lobby.OnCharDataSavingCompleted(dwJID, TRUE);
    else
        LogPrintf(0x1000000, "SR_RESET_CLIENT_ACK:: Can't find LobbyEntry! [JID: %d]", dwJID);
}

// 0x7803 (shard manager): the character data goes to the client. Mode 3 is answered at once,
// the others keep the relay for the 0x3012 answer.
void CMainProcess::OnEnterGameReq(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    LobbyEntry* pEntry = m_Lobby.Find(dwJID);
    WORD wResult;
    if (!pEntry)
    {
        LogPrintf(0x1000000, "SR_ENTERGAME_REQ:: Can't find LobbyEntry! [JID: %d]", dwJID);
        wResult = GS_LOGIN_NO_ENTRY;
    }
    else
    {
        pEntry->m_dwLastTick = GetTickCount();
        BYTE byMode = pEntry->m_byMode;
        wResult = EnterGame(pMsg, pEntry);
        if (wResult == GS_LOGIN_OK)
        {
            if (byMode == 0xFF)
            {
                BSAssertFail();
            }
            else if (byMode == 3)
            {
                CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
                pReply->SetOpcode(GS_MSG_ENTER_GAME_ACK);
                BYTE byResult = 1;
                pReply->WriteBytes(&dwJID, 4);
                pReply->WriteBytes(&byResult, 1);
                pReply->WriteBytes(&byMode, 1);
                SendRelayReply(g_dwShardManagerSession, dwRelayID, pReply);
                return;
            }
            // EnterGame deleted the entry of every mode but 1 / 2 (it removes it from the lobby
            // with GS_LOGIN_OK): the entry is looked up again (the original writes the relay ID
            // into freed memory).
            pEntry = m_Lobby.Find(dwJID);
            if (pEntry)
                pEntry->m_dwRelayID = dwRelayID;
            return;
        }
    }
    SendRelayReply(g_dwShardManagerSession, dwRelayID,
                   MainProcess_NewLoginError(GS_MSG_ENTER_GAME_ACK, dwJID, wResult));
}

void CMainProcess::LogInvalidPosition(CGObjPC* pPC)
{
    if (pPC && pPC->GetCharID())
        LogPrintf(0x2000000, "Char Login Failed(Invalid Pos): %s", GObj_Cast(pPC)->GetCharName());
}

void CMainProcess::CheckLoginGameWorld(CGObjPC* pPC, BYTE byMode)
{
    if (byMode != 1 || !pPC)
        return;
    CGameWorldMgr* pMgr = GetSingleton_CGameWorldMgr();
    GOBJ_POSITION pos;
    CGameWorld* pWorld = pMgr->FindWorld(GObj_Cast(pPC)->GetWorldID(&pos)->wGameWorldID);
    if (!pWorld)
    {
        ::BSAssertFail();
        DWORD dwCharID = pPC->GetCharID();
        DWORD dwJID = GObj_Cast(pPC)->GetJID();
        LogPrintf(0x2000001, "invalidate GameWorld ID = %s [JID:%d, CharID:%d]",
                  GObj_Cast(pPC)->GetCharName(), dwJID, dwCharID);
        return;
    }
    if (pWorld->CheckEnter(pPC, GObj_Cast(pPC)->GetWorldID(&pos)->wRegionID) == 1)
        return;
    WORD wWorldID;
    GOBJ_ENTRY_POINT point;
    if (pWorld->GetEntryPoint(pPC, &wWorldID, &point) == 1)
    {
        Vector3 vPos = { point.vPos.x, point.vPos.y, point.vPos.z };
        pPC->SetPosition(&vPos, point.wRegionID, wWorldID);
    }
    else
    {
        ::BSAssertFail();
    }
}

WORD CMainProcess::EnterGame(CMsg* pMsg, LobbyEntry* pEntry)
{
    if (!pEntry)
        BSAssertFail();
    DWORD dwJID = pEntry->m_Info.dwJID;
    BYTE byMode = pEntry->m_byMode;
    WORD wResult;
    if (pEntry->m_nState != 1)
    {
        LogPrintf(0x1000000, "EnterGame:: Invalid LOGIN sequence!", dwJID);
        wResult = GS_LOGIN_BAD_SEQUENCE;
    }
    else if (!pEntry->m_pPC)
    {
        LogPrintf(0x1000000, "LobbyEntry Character Instance Pointer is NULL!! [JID: %d]", dwJID);
        wResult = GS_LOGIN_NO_ENTRY;
    }
    else
    {
        CGObjPC* pPC = pEntry->m_pPC;
        WORD wValue = 0;
        pMsg->Read(wValue);
        pPC->SetEnterGameValue(wValue);
        if (byMode == 1)
        {
            CMsg* pBegin = pPC->AllocClientMsg(GS_MSG_CHAR_DATA_BEGIN);
            BYTE byOne = 1;
            pBegin->WriteBytes(&byOne, 1);
            pPC->SendClientMsg(pBegin);
        }
        switch (byMode)
        {
        case 1:
        case 2:
        {
            DWORD dwElapsed = pEntry->m_dwLastTick - pEntry->m_dwPrepareTick;
            if (dwElapsed > 60000)
                LogPrintf(0, "[JID: %d]ElapsedTime Before MyCharacterData: %dms", dwJID,
                          dwElapsed);
            pEntry->m_fElapsed = 0.0f;
            pEntry->m_nState = 2;
            // A login inside a running siege goes back to the saved return point (names of
            // the checks provisional).
            GOBJ_POSITION pos;
            if (byMode == 1
                && GetSingleton_CGameWorldMgr()->IsSiegeWorld(
                       GObj_Cast(pPC)->GetWorldID(&pos)->wGameWorldID)
                && GetSingleton_CSiegeFortressMgr()->IsSiegeRunning())
            {
                WORD wGameWorldID = GObj_Cast(pPC)->GetWorldID(&pos)->wGameWorldID;
                GetSingleton_CGameWorldMgr()->OnLoginInSiegeWorld(wGameWorldID);
                Vector3 vPos = { 0.0f, 0.0f, 0.0f };
                DWORD dwRegion = 0;
                DWORD dwWorld = 0;
                pPC->GetReturnPoint((WORD*)&dwRegion, &vPos, &dwWorld);
                if (!(WORD)dwRegion
                    || !MapFindValue(GetSingleton_CGameReferenceData()->GetRegionMap(),
                                     (DWORD)(WORD)dwRegion)
                    || !GetSingleton_CGameWorldMgr()->CanReturnTo(dwWorld))
                {
                    wResult = GS_LOGIN_ENTER_WORLD_FAILED;
                    break;
                }
                pPC->SetPosition(&vPos, (WORD)dwRegion, dwWorld);
            }
            CheckLoginGameWorld(pPC, byMode);
            pPC->PrepareEnterWorld();
            pPC->SendEnterWorldData();
            if (m_ShardInfo.bServerEventSystem == 1)
            {
                GetSingleton_CServerEventMiddleman()->SendServerEventDataForEnterGame(pPC);
                GetSingleton_CServerEventMiddleman()->SendServerEventRemainRewardTimeForEnterGame(
                    pPC);
            }
            // The entry stays in the lobby until 0x3012.
            return GS_LOGIN_OK;
        }
        case 3:
            pPC->SendEnterWorldData();
            if (GetSingleton_CGame()->EnterWorld(pEntry))
            {
                wResult = GS_LOGIN_OK;
                break;
            }
            LogInvalidPosition(pPC);
            LogPrintf(0x1000000, "CMainProcess::EnterGame, Game::EnterWorld() failed!! [JID: %d]",
                      dwJID);
            wResult = GS_LOGIN_ENTER_WORLD_FAILED;
            break;
        case 4:
            LogPrintf(0x1000000, "WHO ARE YOU!!! [JID: %d]", dwJID);
            BSAssertFail();
            wResult = GS_LOGIN_BAD_SEQUENCE;
            break;
        default:
            wResult = GS_LOGIN_OK;
            break;
        }
    }
    // Mode 3 and the unknown modes leave the lobby here as well, with GS_LOGIN_OK (OnEnterGameReq looks
    // the entry up again).
    m_Lobby.Remove(dwJID);
    return wResult;
}

// 0x3012 (client): the client is ready; the player enters the game world and the 0x7803 relay
// of the shard manager gets its answer (or 0xB003 goes unrelayed without one).
void CMainProcess::OnReadyToPlay(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwRelayID = 0;
    BYTE byMode = 0;
    WORD wResult;
    LobbyEntry* pEntry = m_Lobby.Find(dwJID);
    if (pEntry)
    {
        byMode = pEntry->m_byMode;
        DWORD dwNow = GetTickCount();
        pEntry->m_dwLastTick = dwNow;
        DWORD dwElapsed = dwNow - pEntry->m_dwPrepareTick;
        if (dwElapsed > 60000)
            LogPrintf(0, "[JID: %d]ElapsedTime Before ReadyToPlay: %dms", dwJID, dwElapsed);
        dwRelayID = pEntry->m_dwRelayID;
        if (pEntry->m_nState == 2)
        {
            if (GetSingleton_CGame()->EnterWorld(pEntry))
            {
                wResult = GS_LOGIN_OK;
            }
            else
            {
                LogInvalidPosition(pEntry->m_pPC);
                LogPrintf(0x1000000, "SR_READY_TO_PLAY, Game::EnterWorld() failed!! [JID: %d]",
                          dwJID);
                wResult = GS_LOGIN_ENTER_WORLD_FAILED;
            }
        }
        else
        {
            LogPrintf(0x1000000, "SR_READY_TO_PLAY, Invalid LOGIN sequence!! [JID: %d]", dwJID);
            wResult = GS_LOGIN_BAD_SEQUENCE;
        }
    }
    else
    {
        LogPrintf(0x1000000, "SR_READY_TO_PLAY, can't find LobbyEntry!! [JID: %d]", dwJID);
        wResult = GS_LOGIN_NO_ENTRY;
    }
    m_Lobby.Remove(dwJID);
    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(GS_MSG_ENTER_GAME_ACK);
    BYTE byResult;
    if (wResult == GS_LOGIN_OK)
    {
        byResult = 1;
        pReply->WriteBytes(&dwJID, 4);
        pReply->WriteBytes(&byResult, 1);
        pReply->WriteBytes(&byMode, 1);
    }
    else
    {
        byResult = 2;
        pReply->WriteBytes(&dwJID, 4);
        pReply->WriteBytes(&byResult, 1);
        pReply->WriteBytes(&wResult, 2);
    }
    if (dwRelayID)
        SendRelayReply(g_dwShardManagerSession, dwRelayID, pReply);
    else
        SendToShardManager(pReply);
}

// 0x7804 (shard manager): logout. A player still in the lobby is dropped (0x7005 {JID, 4}), one
// in the world is logged out (0xB004 {JID, 1}).
void CMainProcess::OnLogoutReq(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    LobbyEntry* pEntry = m_Lobby.Detach(dwJID);
    CMsg* pReply;
    BYTE byResult;
    if (pEntry)
    {
        delete pEntry;
        pReply = g_pBSNet->AllocMsg(FALSE);
        pReply->SetOpcode(GS_MSG_LOGOUT_LOBBY_ACK);
        byResult = 4;
    }
    else
    {
        CGObjPC* pPC = CGame::FindPCByJID(dwJID);
        if (pPC)
            pPC->Logout(FALSE);
        pReply = g_pBSNet->AllocMsg(FALSE);
        pReply->SetOpcode(GS_MSG_LOGOUT_ACK);
        byResult = 1;
    }
    pReply->WriteBytes(&dwJID, 4);
    pReply->WriteBytes(&byResult, 1);
    SendRelayReply(g_dwShardManagerSession, dwRelayID, pReply);
}

// 0x6903 (shard manager): a DWORD of the player (+0x2300).
void CMainProcess::OnBillingExtra(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID;
    DWORD dwValue;
    pMsg->Read(dwJID);
    pMsg->Read(dwValue);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (pPC)
        pPC->m_dw2300 = dwValue;
}

// sub_404880
void sShardInfo::Read(CMsg* pMsg)
{
    pMsg->Read(nLocale);
    pMsg->Read(bTeenage);
    pMsg->Read(b05);
    *pMsg >> strCrestFtpUrl;
    pMsg->Read(bRequestPeriod);
    pMsg->Read(bSiegeRunning);
    pMsg->Read(bTaxPeriod);
    pMsg->Read(stPrevSiegeBegin);
    pMsg->Read(stSiegeBegin);
    pMsg->Read(stSiegeEnd);
    pMsg->Read(stPeriodBegin);
    pMsg->Read(stPeriodEnd);
    *pMsg >> strBillingServerUrl;
    pMsg->Read(byMeterRateFirstHour);
    pMsg->Read(byMeterRateSecondHour);
    pMsg->Read(bFlagEvent);
    pMsg->Read(bBattleArenaRandom);
    pMsg->Read(bBattleArenaParty);
    pMsg->Read(bBattleArenaGuild);
    pMsg->Read(bBattleArenaJob);
    pMsg->Read(bArenaMatchOccupy);
    pMsg->Read(bArenaMatchPoint);
    pMsg->Read(bArenaMatchFlag);
    pMsg->Read(wBattleArenaFlags);
    pMsg->Read(bServerEventSystem);
}

// 0x3C06 (shard manager): the shard information. The billing URL goes to the multi-farm CGI
// caller; the meter rate hours are taken when 0 < first < second < 24.
void CMainProcess::OnShardInfo(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    m_ShardInfo.Read(pMsg);
    if (!g_pCgiCallForMuiltiFarmMgr)
        BSAssertFail();
    g_pCgiCallForMuiltiFarmMgr->SetBaseURL(m_ShardInfo.strBillingServerUrl.c_str());
    BYTE byFirst = m_ShardInfo.byMeterRateFirstHour;
    BYTE bySecond = m_ShardInfo.byMeterRateSecondHour;
    BYTE* pMeterRate = MeterRateConfig_GetStatic();
    if (byFirst && bySecond && byFirst < 24 && bySecond < 24 && byFirst < bySecond)
    {
        pMeterRate[0] = byFirst;
        pMeterRate[1] = bySecond;
    }
}

// 0x3D02 (shard manager): a packet for the player's client, {DWORD JID, WORD opcode, payload}.
void CMainProcess::OnRelayMsgToClient(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID;
    WORD wOpcode;
    pMsg->Read(dwJID);
    pMsg->Read(wOpcode);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        pMsg->SkipRemaining();
        return;
    }
    CMsg* pOut = pPC->AllocClientMsg(wOpcode);
    pOut->CopyPayloadFrom(pMsg, 1);
    pPC->SendClientMsg(pOut);
}

// 0x3510 (shard manager): the open market request of the player.
void CMainProcess::OnOpenMarketSoldItemNotice(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    pMsg->Read(dwJID);
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC)
    {
        pMsg->SkipRemaining();
        return;
    }
    if (!g_pOpenMarketMgr)
        BSAssertFail();
    COpenMarketMgr::OnSoldItemNotice(pMsg, pPC);
}
