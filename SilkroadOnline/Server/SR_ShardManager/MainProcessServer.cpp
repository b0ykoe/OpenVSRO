// CMainProcess: the game server broadcasts, the state changes of the server bodies and the
// requests of the GlobalManager, the shard maintainer, the SMC console and the billing.

#include "SR_ShardManager/MainProcess.h"
#include "SR_ShardManager/MainProcessWorld1.h"

#include <vector>

#include "BSNet/IBSNet.h"
#include "ServerFramework/CertArch.h"
#include "Common/Framework/MassiveMsg.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_ShardManager/Guild.h"
#include "SR_ShardManager/TrainingCamp.h"
#include "SR_ShardManager/ServerEventMgr.h"
#include "SR_ShardManager/AQScheduleJobs.h"
#include "SR_ShardManager/AQServerEvent.h"
#include "SR_ShardManager/OneByOneProcessor.h"

using namespace ServerFramework;

extern IBSNet* g_pBSNet;

namespace
{

template <class T>
T* Asserted(T* p)
{
    if (!p)
        BSAssertFail();
    return p;
}

CMsg* AllocMsg(WORD wOpcode)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(wOpcode);
    return pMsg;
}

void SendAndRelease(DWORD_PTR dwSessionID, CMsg* pMsg)
{
    g_pBSNet->SendMsg(dwSessionID, pMsg);
    g_pBSNet->ReleaseMsg(pMsg);
}

void WriteByte(CMsg* pMsg, BYTE b)
{
    pMsg->WriteBytes(&b, 1);
}

// The 0x3C03 time packet: year .. second of the SYSTEMTIME.
void WriteTime(CMsg* pMsg, const SYSTEMTIME& st)
{
    pMsg->WriteBytes(&st.wYear, 2);
    pMsg->WriteBytes(&st.wMonth, 2);
    pMsg->WriteBytes(&st.wDay, 2);
    pMsg->WriteBytes(&st.wHour, 2);
    pMsg->WriteBytes(&st.wMinute, 2);
    pMsg->WriteBytes(&st.wSecond, 2);
}

// The game server bodies of this shard (the server body list, without this server).
bool IsGameServerOfShard(const SERVER_BODY* pBody)
{
    return pBody->pShard == g_pSelfBody->pShard
        && pBody->pModule == CertModule_FindByName("SR_GameServer");
}

// The shard ID of the packets (the first WORD of the shard record).
const WORD* ShardIDPtr()
{
    return &g_pSelfBody->pShard->wID;
}

WORD GlobalManagerID()
{
    return g_pSelfBody->pDivision->wGlobalManagerID;
}

// The punishment slots in the login data (sUserLoginInfo + 0x1C, 17 bytes each: an active
// byte and the 16-byte punishment). sPunishmentPeriod::SetSlot (0x41b380) indexes them with
// bySlot - 3 and asserts bySlot <= 4.
BYTE* PunishmentSlot(CUser* pUser, BYTE bySlot)
{
    return pUser->m_LoginInfo.ab01C + ((int)bySlot - 3) * 17;
}

struct PUNISHMENT_DATA
{
    BYTE ab[16];
};

struct PUNISHMENT_BLOCK
{
    BYTE ab[0x110];
};

void Punishment_SetSlot(CUser* pUser, BYTE bySlot, const PUNISHMENT_DATA& data)
{
    if (bySlot > 4)
        BSAssertFail();
    BYTE* pSlot = PunishmentSlot(pUser, bySlot);
    memcpy(pSlot + 1, data.ab, sizeof(data.ab));
    pSlot[0] = 1;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// Game servers

int CMainProcess::BroadcastToGameServers(CMsg* pMsg, DWORD dwExceptSession)
{
    for (ServerBodyList::iterator it = g_pServerBodyList->begin();
         it != g_pServerBodyList->end(); ++it)
    {
        SERVER_BODY* pBody = *it;
        if (pBody == g_pSelfBody || pBody->nState != 5 || !IsGameServerOfShard(pBody))
            continue;
        SERVER_CORD* pCord = ServerBody_Find(pBody->wID);
        if (pCord && pCord->dwSessionID)
        {
            if (!dwExceptSession || dwExceptSession != pCord->dwSessionID)
                g_pBSNet->SendMsg(pCord->dwSessionID, pMsg);
        }
    }
    return g_pBSNet->ReleaseMsg(pMsg);
}

int CMainProcess::BroadcastToAllGameServers(CMsg* pMsg)
{
    for (ServerBodyList::iterator it = g_pServerBodyList->begin();
         it != g_pServerBodyList->end(); ++it)
    {
        SERVER_BODY* pBody = *it;
        if (pBody == g_pSelfBody || !IsGameServerOfShard(pBody))
            continue;
        SERVER_CORD* pCord = ServerBody_Find(pBody->wID);
        if (pCord && pCord->dwSessionID)
            g_pBSNet->SendMsg(pCord->dwSessionID, pMsg);
    }
    return g_pBSNet->ReleaseMsg(pMsg);
}

BOOL CMainProcess::SendToServerBody(CMsg* pMsg, WORD wBodyID, DWORD dwJID)
{
    SERVER_BODY* pBody = NULL;
    if (ServerBody_Find(wBodyID))
        pBody = ServerBodyInfo_Find(wBodyID);
    if (!pBody || pBody->nState != 5)
    {
        g_pBSNet->ReleaseMsg(pMsg);
        return FALSE;
    }
    return RelayMsgToBody_6008(GetSingleton_CMainProcess(), pMsg, pBody->wID, 0, 0, dwJID);
}

BOOL CMainProcess::AreAllGameServersReady()
{
    for (ServerBodyList::iterator it = g_pServerBodyList->begin();
         it != g_pServerBodyList->end(); ++it)
    {
        SERVER_BODY* pBody = *it;
        if (pBody == g_pSelfBody || !IsGameServerOfShard(pBody))
            continue;
        if (pBody->nState != 5)
            return FALSE;
        SERVER_CORD* pCord = ServerBody_Find(pBody->wID);
        if (!pCord || !pCord->dwSessionID)
            return FALSE;
    }
    return TRUE;
}

// vf43: the GlobalManager gets the user list when it comes up; a game server of the shard gets
// the time (state 4), the weather and the server events (state 5) and the shard info.
void CMainProcess::OnServerBodyStateChanged(SERVER_BODY* pBody, int nOldState)
{
    if (pBody->wID == GlobalManagerID())
    {
        if ((pBody->nState == 5 || pBody->nState == 4) && (!nOldState || nOldState == 3))
        {
            CMassiveMsg* pMassive = CMassiveMsg::Alloc(MASSIVE_MODE_WRITE);
            pMassive->SetOpcode(0x620C);
            if (GetSingleton_CClientManager()->SerializeUserList(pMassive))
            {
                if (!RelayMassiveMsgToBody_6008(pMassive, this, GlobalManagerID(), 0, 0))
                    BSAssertFail();
            }
            else
            {
                pMassive->Free();
            }
        }
        return;
    }
    if (pBody->pModule != CertModule_FindByName("SR_GameServer")
        || pBody->pShard != g_pSelfBody->pShard)
        return;
    SERVER_CORD* pCord = ServerBody_Find(pBody->wID);
    if (!pCord || !pCord->dwSessionID)
        return;
    if (pBody->nState == 4)
    {
        SYSTEMTIME st;
        GetLocalTime(&st);
        CMsg* pTime = AllocMsg(0x3C03);
        WriteTime(pTime, st);
        SendAndRelease(pCord->dwSessionID, pTime);
    }
    if (pBody->nState == 5)
    {
        BroadcastWeatherActive();
        if (m_ShardInfo.bServerEventSystem == 1)
            Asserted(g_pServerEventMgr)->SendRewardListOnce();
    }
    int nState = pBody->nState;
    if (nState == 2 || nState == 3 || nState == 4 || nState == 5)
    {
        if (m_ShardInfo.nLocale != SHARD_LOCALE_NONE)
        {
            CMsg* pInfo = AllocMsg(SHARD_MSG_SHARD_INFO);
            m_ShardInfo.Write(pInfo);
            SendAndRelease(pCord->dwSessionID, pInfo);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// GlobalManager and SMC console

void CMainProcess::OnMsg_A20C(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    pMsg->SkipRemaining();
    LogPrintf(0, "concurrent shard user info. has been successfully sent to global manager.");
}

// 0x4004 {DWORD, string operator, string notice}: the notice goes to every game server as chat
// type 7; the console gets 0x8004 {1, shard ID, notice}.
void CMainProcess::OnMsg_4004(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    if (!g_pSelfBody)
    {
        CMsg* pReply = AllocMsg(0x8004);
        WriteByte(pReply, 2);
        // Shard ID 0: the original reads it through the missing self body.
        WORD wShardID = 0;
        pReply->WriteBytes(&wShardID, 2);
        SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
        return;
    }
    DWORD dw = 0;
    std::string strOperator;
    std::string strNotice;
    pMsg->Read(dw);
    Msg_ReadString(pMsg, strOperator);
    Msg_ReadString(pMsg, strNotice);

    CMsg* pChat = AllocMsg(SHARD_MSG_RELAY_TO_CLIENTS);
    WORD wInner = 0x7025;
    pChat->WriteBytes(&wInner, 2);
    WriteByte(pChat, 7);
    Msg_WriteString(pChat, strNotice.c_str());
    BroadcastToGameServers(pChat, 0);

    CMsg* pReply = AllocMsg(0x8004);
    WriteByte(pReply, 1);
    pReply->WriteBytes(ShardIDPtr(), 2);
    Msg_WriteString(pReply, strNotice.c_str());
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
}

// 0x400A {DWORD, string, BYTE, string name}: 0x800A {"QueryOnlineCharJidReq", BYTE, name, JID
// of the online character or -1}.
void CMainProcess::OnMsg_400A(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dw = 0;
    BYTE by = 0;
    std::string str;
    std::string strName;
    pMsg->Read(dw);
    Msg_ReadString(pMsg, str);
    pMsg->Read(by);
    Msg_ReadString(pMsg, strName);
    CMassiveMsg* pReply = CMassiveMsg::Alloc(MASSIVE_MODE_WRITE);
    pReply->SetOpcode(0x800A);
    pReply->WriteString(std::string("QueryOnlineCharJidReq").c_str());
    CUser* pUser = GetSingleton_CClientManager()->FindUserByCharName(strName);
    DWORD dwJID = pUser ? pUser->m_LoginInfo.dwJID : (DWORD)-1;
    pReply->Write(&by, 1);
    WORD wLen = (WORD)lstrlenA(strName.c_str());
    pReply->Write(&wLen, 2);
    if (wLen)
        pReply->Write(strName.c_str(), wLen);
    pReply->Write(&dwJID, 4);
    SendRelayReplyMassive(pMsg->m_dwSessionID, dwRelayID, pReply);
}

// 0x4009 {DWORD, string, string name}: 0x8009 {"QueryCharOnlineStatusReq", name, BYTE online}.
void CMainProcess::OnMsg_4009(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dw = 0;
    std::string str;
    std::string strName;
    pMsg->Read(dw);
    Msg_ReadString(pMsg, str);
    Msg_ReadString(pMsg, strName);
    CMassiveMsg* pReply = CMassiveMsg::Alloc(MASSIVE_MODE_WRITE);
    pReply->SetOpcode(0x8009);
    pReply->WriteString(std::string("QueryCharOnlineStatusReq").c_str());
    BYTE byOnline = 0;
    CUser* pUser = GetSingleton_CClientManager()->FindUserByCharName(strName);
    if (pUser)
    {
        if (pUser->GetState() == USER_STATE_IN_GAME
            && pUser->m_LoginInfo.strCharName.compare(strName) == 0)
            byOnline = 1;
    }
    WORD wLen = (WORD)lstrlenA(strName.c_str());
    pReply->Write(&wLen, 2);
    if (wLen)
        pReply->Write(strName.c_str(), wLen);
    pReply->Write(&byOnline, 1);
    SendRelayReplyMassive(pMsg->m_dwSessionID, dwRelayID, pReply);
}

// 0x4014 {DWORD, string, DWORD command, [DWORD count, JIDs] for the commands 0 and 1}: the
// suspected user list; 0x8014 {"Invetigate Suspect User", DWORD result, WORD shard, command,
// count, JIDs}.
void CMainProcess::OnMsg_4014(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dw = 0;
    std::string str;
    std::vector<DWORD> vecJID;
    DWORD dwCommand = 0;
    pMsg->Read(dw);
    Msg_ReadString(pMsg, str);
    pMsg->Read(dwCommand);
    if (dwCommand <= 1)
    {
        DWORD dwCount = 0;
        pMsg->Read(dwCount);
        for (DWORD i = dwCount; i; --i)
        {
            DWORD dwJID = 0;
            pMsg->Read(dwJID);
            vecJID.push_back(dwJID);
        }
    }
    CMsg* pReply = AllocMsg(0x8014);
    Msg_WriteString(pReply, std::string("Invetigate Suspect User").c_str());
    DWORD dwResult = SendSuspectedUserCommand(&vecJID, dwCommand);
    DWORD dwCount = (DWORD)vecJID.size();
    pReply->WriteBytes(&dwResult, 4);
    pReply->WriteBytes(&g_pSelfBody->wShardID, 2);
    pReply->WriteBytes(&dwCommand, 4);
    pReply->WriteBytes(&dwCount, 4);
    for (size_t i = 0; i < vecJID.size(); ++i)
        pReply->WriteBytes(&vecJID.at(i), 4);
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);   // releases the reply
}

// 0x4021 {DWORD, string, six WORDs}: sets the local time of the machine (only with
// OsTimeChangeState in Server.cfg) and gives the new time to the game servers.
void CMainProcess::OnMsg_4021(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    if (!m_ShardInfo.dwOsTimeChangeState)
    {
        CMsg* pReply = AllocMsg(0x8021);
        std::string str("Schedule Prepare");
        Msg_WriteString(pReply, str.c_str());
        WriteByte(pReply, 2);
        SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
        LogPrintf(0x2000001,
                  "Os Time Change is Failed ( Check to Server.cfg - OsTimeChangeState )");
        return;
    }
    std::string str;
    SYSTEMTIME stOld;
    SYSTEMTIME stNew;
    memset(&stOld, 0, sizeof(stOld));
    memset(&stNew, 0, sizeof(stNew));
    GetLocalTime(&stOld);
    DWORD dw = 0;
    pMsg->Read(dw);
    Msg_ReadString(pMsg, str);
    pMsg->Read(stNew.wYear);
    pMsg->Read(stNew.wMonth);
    pMsg->Read(stNew.wDay);
    pMsg->Read(stNew.wHour);
    pMsg->Read(stNew.wMinute);
    pMsg->Read(stNew.wSecond);
    SetLocalTime(&stNew);
    GetLocalTime(&stNew);

    CMsg* pTime = AllocMsg(0x3C03);
    WriteTime(pTime, stNew);
    BroadcastToAllGameServers(pTime);

    CMsg* pReply = AllocMsg(0x8021);
    std::string strTitle("Schedule Prepare");
    Msg_WriteString(pReply, strTitle.c_str());
    WriteByte(pReply, 1);
    pReply->WriteBytes(&stNew, sizeof(stNew));
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
    LogPrintf(0x2000001,
              "Os Time Change is OK !! %02d:%02d:%02d - %02d:%02d:%02d -> %02d:%02d:%02d - "
              "%02d:%02d:%02d",
              stOld.wYear, stOld.wMonth, stOld.wDay, stOld.wHour, stOld.wMinute, stOld.wSecond,
              stNew.wYear, stNew.wMonth, stNew.wDay, stNew.wHour, stNew.wMinute, stNew.wSecond);
}

// ---------------------------------------------------------------------------------------------
// Admin query jobs that only release a job whose request cannot be read

void CMainProcess::PostAdminQueryJob(AQ_Base* pJob, BOOL bRequestRead)
{
    if (!bRequestRead)
    {
        pJob->ReturnToPool();
        return;
    }
    GetSingleton_CMainProcess()->SendOverlapJob(pJob, m_pOverlapProcessTask);
}

void CMainProcess::OnMsg_4019(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    AQ_ScheduleInit* pJob = AQ_ScheduleInit::Alloc();
    PostAdminQueryJob(pJob, pJob->ReadRequestParam(pMsg, dwRelayID, pMsg->m_dwSessionID));
}

void CMainProcess::OnMsg_401A(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    AQ_ScheduleDefine* pJob = AQ_ScheduleDefine::Alloc();
    PostAdminQueryJob(pJob, pJob->ReadRequestDefine(pMsg, dwRelayID, pMsg->m_dwSessionID));
}

void CMainProcess::OnMsg_401B(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    AQ_ScheduleChange* pJob = AQ_ScheduleChange::Alloc();
    PostAdminQueryJob(pJob, pJob->ReadRequestChange(pMsg, dwRelayID));
}

void CMainProcess::OnMsg_4020(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    AQ_ScheduleLog* pJob = AQ_ScheduleLog::Alloc();
    PostAdminQueryJob(pJob, pJob->ReadRequestRange(pMsg, dwRelayID));
}

void CMainProcess::OnMsg_4022(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    AQ_StandardShardScheduleInfo* pJob = AQ_StandardShardScheduleInfo::Alloc();
    PostAdminQueryJob(pJob, pJob->ReadRequestParam(pMsg, dwRelayID, pMsg->m_dwSessionID));
}

void CMainProcess::OnMsg_4023(CMsg*, DWORD dwRelayID, DWORD_PTR, CMassiveMsg* pMassive)
{
    AQ_ScheduleChangeStandardShard* pJob = AQ_ScheduleChangeStandardShard::Alloc();
    PostAdminQueryJob(pJob, pJob->ReadRequestList(pMassive, dwRelayID, pMassive->m_dw36));
}

void CMainProcess::OnMsg_4018(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    AQ_ServerEventLog_HandleRequest(pMsg, dwRelayID);
}

// ---------------------------------------------------------------------------------------------
// Shard maintainer answers (0x380E)

void CMainProcess::OnMsg_380E(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    WORD wType = pMsg->ReadForwardOnly<WORD>();
    switch (wType)
    {
    case 1:
        {
            // A deleted character was removed for good: the user's lobby, the GlobalManager
            // (0x620F), the guild and the training camp forget it.
            DWORD dwJID = 0;
            DWORD dwCharID = 0;
            DWORD dwGuildID = 0;
            std::string strRemovedName;
            std::string strName;
            pMsg->Read(dwJID);
            pMsg->Read(dwCharID);
            pMsg->Read(dwGuildID);
            Msg_ReadString(pMsg, strName);
            CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
            if (pUser)
            {
                if (pUser->RemoveCharacterByID(dwCharID, strRemovedName) == 1)
                {
                    if (pUser->m_dwState == MAKELONG(USER_STATE_LOBBY, 0))
                    {
                        CMsg* pAck = Msg_Build2209(SHARD_MSG_CHAR_LOBBY_ACK,
                                                   pUser->m_LoginInfo.dwClientSessionID);
                        WriteByte(pAck, 6);
                        WriteByte(pAck, 1);
                        Msg_WriteString(pAck, strRemovedName.c_str());
                        SendAndRelease(pUser->m_LoginInfo.dwAgentSessionID, pAck);
                    }
                    CMsg* pRemoved = AllocMsg(0x620F);
                    pRemoved->WriteBytes(ShardIDPtr(), 2);
                    pRemoved->WriteBytes(&dwJID, 4);
                    Msg_WriteString(pRemoved, strRemovedName.c_str());
                    RelayMsgToBody_6008(this, pRemoved, GlobalManagerID(), 0, 0, dwJID);
                }
            }
            else
            {
                CMsg* pRemoved = AllocMsg(0x620F);
                pRemoved->WriteBytes(ShardIDPtr(), 2);
                pRemoved->WriteBytes(&dwJID, 4);
                Msg_WriteString(pRemoved, strName.c_str());
                if (!RelayMsgToBody_6008(this, pRemoved, GlobalManagerID(), 0, 0, dwJID))
                    LogPrintf(0x2000000, "Division Manager Relay Msg Failed!!! (%d)", 5881);
            }
            if (dwGuildID)
            {
                Asserted(g_pGuildManager);
                g_pGuildManager->RemoveMember(dwGuildID, dwCharID, 3);
            }
            CTrainingCampCommon* pCamp =
                Asserted(g_pTrainingCampManager)->FindCampByChar(dwCharID);
            if (pCamp)
            {
                DWORD dwCampID = pCamp->GetID();
                Asserted(g_pTrainingCampManager);
                g_pTrainingCampManager->KickMember(3, dwCampID, dwCharID);
            }
            break;
        }
    case 3:
        {
            // The answer of a character restore (CharLobby_OnRestore).
            DWORD dwJID = 0;
            DWORD dwCharID = 0;
            BYTE byResult = 0;
            pMsg->Read(dwJID);
            pMsg->Read(dwCharID);
            pMsg->Read(byResult);
            CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
            if (!pUser)
                break;
            if (pUser->m_dwState != USER_STEP_RESTORE)
            {
                DisconnectUser(dwJID, 6);
                break;
            }
            if (byResult == 1)
                pUser->CancelCharDeletion(dwCharID);
            pUser->m_dwStateTime = 0;
            pUser->m_dwState = MAKELONG(USER_STATE_LOBBY, 0);
            CMsg* pAck = Msg_Build2209(SHARD_MSG_CHAR_LOBBY_ACK,
                                       pUser->m_LoginInfo.dwClientSessionID);
            WriteByte(pAck, 5);
            if (byResult == 1)
            {
                WriteByte(pAck, 1);
            }
            else
            {
                BYTE byError = pMsg->ReadForwardOnly<BYTE>();
                WriteByte(pAck, 2);
                WriteByte(pAck, byError);
            }
            SendAndRelease(pUser->m_LoginInfo.dwAgentSessionID, pAck);
            break;
        }
    case 5:
    case 6:
        {
            // The crest uploader's answer: 5 guild, 6 alliance.
            DWORD dwRequestID = 0;
            DWORD dwSessionID = 0;
            DWORD dwID = 0;
            DWORD dwCrestRev = 0;
            BYTE byResult = 0;
            pMsg->Read(dwRequestID);
            pMsg->Read(dwSessionID);
            pMsg->Read(dwID);
            pMsg->Read(dwCrestRev);
            pMsg->Read(byResult);
            Asserted(g_pGuildManager);
            if (byResult == 2)
                CGuildManager::SendCrestError(dwRequestID, dwSessionID);
            else
                CGuildManager::OnCrestRevUpdate((BYTE)((wType != 5) + 1), dwRequestID,
                                              dwSessionID, dwID, (int)dwCrestRev);
            break;
        }
    default:
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Billing and punishment

// 0x6A00 {DWORD JID, DWORD, DWORD, BYTE, BYTE} of the GlobalManager: acknowledged with 0xAA00,
// passed to the user's game server as 0xB808 {0xAA00, JID, ...}.
void CMainProcess::OnMsg_6A00(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, AllocMsg(0xAA00));
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser || !pUser->m_LoginInfo.dwGameServerSession)
    {
        pMsg->SkipRemaining();
        return;
    }
    DWORD dwSession = pUser->m_LoginInfo.dwGameServerSession;
    DWORD dw1 = 0;
    DWORD dw2 = 0;
    BYTE by1 = 0;
    BYTE by2 = 0;
    pMsg->Read(dw1);
    pMsg->Read(dw2);
    pMsg->Read(by1);
    pMsg->Read(by2);
    CMsg* pOut = AllocMsg(SHARD_MSG_RELAY_TO_CLIENTS);
    WORD wInner = 0xAA00;
    pOut->WriteBytes(&wInner, 2);
    pOut->WriteBytes(&dwJID, 4);
    pOut->WriteBytes(&dw1, 4);
    pOut->WriteBytes(&dw2, 4);
    pOut->WriteBytes(&by1, 1);
    pOut->WriteBytes(&by2, 1);
    SendAndRelease(dwSession, pOut);
}

void CMainProcess::OnMsg_A900(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    BYTE byResult = 0;
    pMsg->Read(dwJID);
    pMsg->Read(byResult);
    if (byResult == 2)
        LogPrintf(0x1000000, "Failed To Start Billing For User[%d]", dwJID);
    pMsg->SkipRemaining();
}

// 0x6903 {DWORD JID, DWORD}: acknowledged with 0xA903, passed to the user's game server.
void CMainProcess::OnMsg_6903(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    DWORD dwValue = 0;
    pMsg->Read(dwJID);
    pMsg->Read(dwValue);
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, AllocMsg(0xA903));
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (pUser && pUser->m_LoginInfo.dwGameServerSession)
    {
        CMsg* pOut = AllocMsg(0x6903);
        pOut->WriteBytes(&dwJID, 4);
        pOut->WriteBytes(&dwValue, 4);
        SendAndRelease(pUser->m_LoginInfo.dwGameServerSession, pOut);
    }
}

// 0x6904 {DWORD JID, DWORD, DWORD} of a game server: relayed to the GlobalManager.
void CMainProcess::OnMsg_6904(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    DWORD dw1 = 0;
    DWORD dw2 = 0;
    pMsg->Read(dwJID);
    pMsg->Read(dw1);
    pMsg->Read(dw2);
    CMsg* pOut = AllocMsg(0x6904);
    pOut->WriteBytes(&dwJID, 4);
    pOut->WriteBytes(&dw1, 4);
    pOut->WriteBytes(&dw2, 4);
    RelayMsgToBody_6008(this, pOut, GlobalManagerID(), 0, 0, dwJID);
}

// 0x6317 {BYTE type, DWORD JID, BYTE slot, [16 bytes]}: a punishment was set (type 0) or lifted
// (type 1); the game server gets 0x3C04, the GlobalManager 0xA317 {1 user found, else 2}.
void CMainProcess::OnMsg_6317(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    BYTE byResult = 2;
    BYTE byType = 0;
    DWORD dwJID = 0;
    BYTE bySlot = 0;
    pMsg->Read(byType);
    pMsg->Read(dwJID);
    pMsg->Read(bySlot);
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (pUser)
    {
        CMsg* pOut = NULL;
        if (byType == 0)
        {
            PUNISHMENT_DATA data;
            pMsg->Read(data);
            Punishment_SetSlot(pUser, bySlot, data);
            pOut = AllocMsg(0x3C04);
            pOut->WriteBytes(&dwJID, 4);
            WriteByte(pOut, 1);
            pOut->WriteBytes(&bySlot, 1);
            pOut->WriteBytes(data.ab, sizeof(data.ab));
        }
        else if (byType == 1)
        {
            if (bySlot > 4)
                BSAssertFail();
            PunishmentSlot(pUser, bySlot)[0] = 0;
            pOut = AllocMsg(0x3C04);
            pOut->WriteBytes(&dwJID, 4);
            WriteByte(pOut, 2);
            pOut->WriteBytes(&bySlot, 1);
        }
        else
        {
            LogPrintf(0x1000000, "Unknown(%d) Punishment Notification", byType);
        }
        if (pOut)
        {
            SendAndRelease(pUser->m_LoginInfo.dwGameServerSession, pOut);
            byResult = 1;
        }
    }
    CMsg* pReply = AllocMsg(0xA317);
    pReply->WriteBytes(&byResult, 1);
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
}

// 0xA318 {DWORD JID, 272 bytes}: the punishment slots of a user that logs in; the agent server
// gets 0xA204 {1} (relayed with the context of the request).
void CMainProcess::OnMsg_A318(CMsg* pMsg, DWORD, DWORD_PTR dwContext, CMassiveMsg*)
{
    DWORD dwJID = 0;
    pMsg->Read(dwJID);
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return;
    pMsg->Read(*reinterpret_cast<PUNISHMENT_BLOCK*>(pUser->m_LoginInfo.ab01C));
    CMsg* pReply = AllocMsg(SHARD_MSG_PREPARE_USER_ACK);
    WriteByte(pReply, 1);
    SendRelayReply(pUser->m_LoginInfo.dwAgentSessionID, dwContext, pReply);
}

// ---------------------------------------------------------------------------------------------
// Silk (one-by-one processor) and relays to the users

// 0x711B {DWORD, DWORD, BYTE, BYTE operation}: a silk history request for the one-by-one
// processor: 0x791F {1, BYTE 0 or 0xFF (cancel), session, DWORD, DWORD, BYTE, BYTE}.
void CMainProcess::OnMsg_711B(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dw1 = 0;
    DWORD dw2 = 0;
    BYTE by1 = 0;
    BYTE byOperation = 0;
    pMsg->Read(dw1);
    pMsg->Read(dw2);
    pMsg->Read(by1);
    pMsg->Read(byOperation);
    CMsg* pOut = AllocMsg(0x791F);
#pragma pack(push, 1)
    struct
    {
        DWORD   dwSessionID;
        DWORD   dw1;
        DWORD   dw2;
        BYTE    by1;
        BYTE    byOperation;
    } req;
#pragma pack(pop)
    req.dwSessionID = pMsg->m_dwSessionID;
    req.dw1 = dw1;
    req.dw2 = dw2;
    req.by1 = by1;
    req.byOperation = byOperation;
    DWORD dwType = 1;
    pOut->WriteBytes(&dwType, 4);
    WriteByte(pOut, (BYTE)(byOperation == 0xFF ? 0xFF : 0));
    pOut->WriteBytes(&req, 14);
    COneByOneProcessor::PostMsg(pOut);
}

// 0xB11C {DWORD session, ...}: passed on as 0xB11B.
void CMainProcess::OnMsg_B11C(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwSession = 0;
    pMsg->Read(dwSession);
    CMsg* pOut = AllocMsg(0xB11B);
    pOut->CopyPayloadFrom(pMsg, 1);
    g_pBSNet->SendMsg(dwSession, pOut);
    g_pBSNet->ReleaseMsg(pOut);
}

// 0xA31A {DWORD request, DWORD session, DWORD, DWORD, ...}: 0xB11B {DWORD, DWORD, ...} to the
// session, and the silk job completed in the one-by-one processor (0xB91F {request, 0xA0, the
// two DWORDs}).
void CMainProcess::OnMsg_A31A(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwRequest = 0;
    DWORD dwSession = 0;
    DWORD dw1 = 0;
    DWORD dw2 = 0;
    pMsg->Read(dwRequest);
    pMsg->Read(dwSession);
    pMsg->Read(dw1);
    pMsg->Read(dw2);
    CMsg* pOut = AllocMsg(0xB11B);
    pOut->WriteBytes(&dw1, 4);
    pOut->WriteBytes(&dw2, 4);
    pOut->CopyPayloadFrom(pMsg, 1);
    SendAndRelease(dwSession, pOut);

    CMsg* pResult = AllocMsg(0xB91F);
    DWORD adwKey[2] = { dw1, dw2 };
    pResult->WriteBytes(&dwRequest, 4);
    WriteByte(pResult, 0xA0);
    pResult->WriteBytes(adwKey, 8);
    COneByOneProcessor::PostMsg(pResult);
}

namespace
{

// OnSR_RELAY_MSG_SM_TO_GS (0x3D02) / OnSR_RELAY_OPEN_MARKET_SOLD_ITEM_NOTICE (0x3510): {DWORD
// JID, ...} to the user's game server.
void RelayToUserGameServer(CMsg* pMsg, WORD wOpcode, const char* pszFunction)
{
    DWORD dwJID = 0;
    pMsg->Read(dwJID);
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
    {
        LogPrintf(0, "[%s] RelayToUser not exist (%ld)", pszFunction, dwJID);
        pMsg->SkipRemaining();
        return;
    }
    DWORD dwSession = pUser->m_LoginInfo.dwGameServerSession;
    CMsg* pOut = AllocMsg(wOpcode);
    pOut->WriteBytes(&dwJID, 4);
    pOut->CopyPayloadFrom(pMsg, 1);
    SendAndRelease(dwSession, pOut);
}

} // namespace

void CMainProcess::OnMsg_3D02(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    RelayToUserGameServer(pMsg, 0x3D02, "CMainProcess::OnSR_RELAY_MSG_SM_TO_GS");
}

void CMainProcess::OnMsg_3510(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    RelayToUserGameServer(pMsg, 0x3510, "CMainProcess::OnSR_RELAY_OPEN_MARKET_SOLD_ITEM_NOTICE");
}
