// CMainProcess: the handlers that pass requests of the game servers to the shard managers and
// relay messages between the game servers.

#include "SR_ShardManager/MainProcess.h"

#include "SR_ShardManager/CallUserMgr.h"
#include "SR_ShardManager/OverlappedJobMgr.h"

#include "BSNet/IBSNet.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_ShardManager/Guild.h"
#include "SR_ShardManager/TrainingCamp.h"
#include "SR_ShardManager/Messenger.h"
#include "SR_ShardManager/PartyManager.h"
#include "SR_ShardManager/Vote.h"
#include "SR_ShardManager/GameWorld.h"
#include "SR_ShardManager/AQLogSelector.h"
#include "SR_ShardManager/AQCharDataSelector.h"
#include "SR_ShardManager/AQStatementJobs.h"
#include "SR_ShardManager/AdminQueryJobs.h"
#include "SR_ShardManager/AQSiegeJobs.h"

using namespace ServerFramework;

extern IBSNet* g_pBSNet;

static void WriteByte(CMsg* pMsg, BYTE b)
{
    pMsg->WriteBytes(&b, 1);
}

static void WriteWord(CMsg* pMsg, WORD w)
{
    pMsg->WriteBytes(&w, 2);
}

template <class T>
static T* Asserted(T* p)
{
    if (!p)
        BSAssertFail();
    return p;
}

// ---------------------------------------------------------------------------------------------
// Forwarders to the shard managers

void CMainProcess::OnMsg_7866(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pPartyManager)->OnPartyRequest(pMsg);
}

void CMainProcess::OnMsg_3864(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pPartyManager)->OnPartyNotify(pMsg);
}

// 0x3833 / 0x7832: one byte is read and dropped (CMsg_ReadByte_4352F0).
void CMainProcess::OnMsg_3833(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pCallUserMgr);
    BYTE b;
    pMsg->Read(b);
}

void CMainProcess::OnMsg_78F7(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pGuildManager)->OnGuildRequest(pMsg);
}

void CMainProcess::OnMsg_78FE(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pGuildManager)->OnGuildNotify(pMsg);
}

void CMainProcess::OnMsg_7C80(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pTrainingCampManager)->OnRequest7C80(pMsg);
}

void CMainProcess::OnMsg_7C81(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pTrainingCampManager)->OnRequest7C81(pMsg);
}

void CMainProcess::OnMsg_7B06(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pMessengerMgr)->OnMessengerRequest(pMsg);
}

void CMainProcess::OnMsg_7908(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pVoteManager)->OnBallot(pMsg);
}

void CMainProcess::OnMsg_7C10(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pGameWorldMgr)->OnWorldListRequest(pMsg);
}

void CMainProcess::OnMsg_7C14(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pGameWorldMgr)->OnMsg_7C14(pMsg);
}

void CMainProcess::OnMsg_7C16(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pGameWorldMgr)->OnMsg_7C16(pMsg);
}

void CMainProcess::OnMsg_BC00(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJobID = pMsg->ReadForwardOnly<DWORD>();
    Asserted(g_pOverlappedJobMgr)->OnAuthorizeAck_BC00(dwJobID, pMsg);
}

void CMainProcess::OnMsg_3167(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwSession = pMsg->m_dwSessionID;
    CMsg* pCopy = g_pBSNet->AllocMsg(FALSE);
    pCopy->SetOpcode(0x3167);
    pCopy->CopyPayloadFrom(pMsg, 0);
    BroadcastToGameServers(pCopy, dwSession);
}

// 0x7C00 {DWORD JID, WORD opcode, ...}: a request that needs the answer of another user; the
// manager of the opcode starts the transaction. Any result but 1 is answered with 0x3C01.
void CMainProcess::OnMsg_7C00(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    WORD wOpcode = 0;
    pMsg->Read(dwJID);
    pMsg->Read(wOpcode);
    WORD wResult;
    switch (wOpcode)
    {
    case 0x7110:
    case 0x7112:
        wResult = Asserted(g_pGuildManager)->OnGuildWarHostileRequest(dwJID,
                                                        wOpcode, pMsg);
        break;
    case 0x706D:
    case 0x7D1B:
        wResult = Asserted(g_pPartyManager)->OnPartyMatchJoinRequest(dwJID,
                                                       wOpcode, pMsg);
        break;
    case 0x702E:
    case 0x7030:
    case 0x751A:
        wResult = Asserted(g_pCallUserMgr)->OnCallUserRequest(dwJID, wOpcode, pMsg);
        break;
    case 0x747E:
        wResult = Asserted(g_pTrainingCampManager)->OnApplyToRecruit(dwJID, wOpcode,
                                              pMsg);
        break;
    case 0x7302:
        wResult = Asserted(g_pMessengerMgr)->OnFriendAddRequest(dwJID, wOpcode,
                                                  pMsg);
        break;
    default:
        BSAssertFail();
        return;
    }
    if (wResult != 1)
    {
        pMsg->SkipRemaining();
        CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
        pReply->SetOpcode(SHARD_MSG_AUTHORIZE_FAILED);
        pReply->WriteBytes(&dwJID, 4);
        pReply->WriteBytes(&wOpcode, 2);
        pReply->WriteBytes(&wResult, 2);
        g_pBSNet->SendMsg(pMsg->m_dwSessionID, pReply);
        g_pBSNet->ReleaseMsg(pReply);
    }
}

// 0x7C84 {string mentor, string apprentice, DWORD exp}: the mentor gets 20 %, the apprentice
// 80 % of the experience as buff (0x7C85 to the game server of the other one).
void CMainProcess::OnMsg_7C84(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    std::string strFirst;
    std::string strSecond;
    DWORD dwExp = 0;
    Msg_ReadString(pMsg, strFirst);
    Msg_ReadString(pMsg, strSecond);
    pMsg->Read(dwExp);
    CUser* pFirst = GetSingleton_CClientManager()->FindUserByCharName(strFirst);
    CUser* pSecond = GetSingleton_CClientManager()->FindUserByCharName(strSecond);
    if (!pFirst)
        return;
    if (!pSecond)
    {
        CMsg* pReply = Msg_Build2209(SHARD_MSG_MENTOR_EXP_BUFF_ACK,
                                     pFirst->m_LoginInfo.dwClientSessionID);
        WriteByte(pReply, 2);
        g_pBSNet->SendMsg(pFirst->m_LoginInfo.dwAgentSessionID, pReply);
        g_pBSNet->ReleaseMsg(pReply);
        return;
    }
    float fExp = (float)(int)dwExp;

    CMsg* pBuff = g_pBSNet->AllocMsg(FALSE);
    pBuff->SetOpcode(SHARD_MSG_MENTOR_EXP_BUFF);
    DWORD dwCharID = pFirst->m_LoginInfo.dwCharID;
    int nAmount = (int)(fExp * (double)0.2f);
    Msg_WriteString(pBuff, strSecond.c_str());
    pBuff->WriteBytes(&dwCharID, 4);
    pBuff->WriteBytes(&nAmount, 4);
    if (!SendToServerBody(pBuff, pSecond->m_LoginInfo.wGameServerBodyID, 0))
    {
        LogPrintf(0, "OnSR_MENTOR_ACTIVATE_MENTOR_EXP_BUFF_REQ : Invalid GameServer "
                     "MentorName(%s)",
                  strSecond.c_str());
        DisconnectUser(pSecond->m_LoginInfo.dwJID, 0xFF);
    }

    pBuff = g_pBSNet->AllocMsg(FALSE);
    pBuff->SetOpcode(SHARD_MSG_MENTOR_EXP_BUFF);
    dwCharID = pSecond->m_LoginInfo.dwCharID;
    nAmount = (int)(fExp * (double)0.8f);
    Msg_WriteString(pBuff, strFirst.c_str());
    pBuff->WriteBytes(&dwCharID, 4);
    pBuff->WriteBytes(&nAmount, 4);
    if (!SendToServerBody(pBuff, pFirst->m_LoginInfo.wGameServerBodyID, 0))
    {
        LogPrintf(0, "OnSR_MENTOR_ACTIVATE_MENTOR_EXP_BUFF_REQ : Invalid GameServer "
                     "MentorName(%s)",
                  strFirst.c_str());
        DisconnectUser(pFirst->m_LoginInfo.dwJID, 0xFF);
    }
}

// ---------------------------------------------------------------------------------------------
// 0x7808: messages of a game server for the other game servers or a user

void CMainProcess::OnMsg_7808(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    WORD wOpcode = pMsg->ReadForwardOnly<WORD>();
    if (wOpcode > 0x7010)
    {
        // 0x7832 is accepted and dropped (0x410b96 jumps to the exit).
        if (wOpcode == 0x7025)
            RelayChat(pMsg);
        else if (wOpcode != 0x7832)
            BSAssertFail();
        return;
    }
    if (wOpcode == 0x7010)
    {
        RelayGMCommand(pMsg);
        return;
    }
    if (wOpcode == 0x300A)
    {
        DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
        CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
        if (pUser)
        {
            CMsg* pOut = Msg_Build2209(0x300A, pUser->m_LoginInfo.dwClientSessionID);
            g_pBSNet->SendMsg(pUser->m_LoginInfo.dwAgentSessionID, pOut);
            g_pBSNet->ReleaseMsg(pOut);
        }
        return;
    }
    if (wOpcode == 0x302C)
    {
        CMsg* pLog = g_pBSNet->AllocMsg(FALSE);
        pLog->SetOpcode(0x6313);
        pLog->CopyPayloadFrom(pMsg, 1);
        RelayMsgToBody_6008(this, pLog, g_pSelfBody->pDivision->wGlobalManagerID, 0, 0, 0);
        return;
    }
    if (wOpcode != 0x300C)
    {
        BSAssertFail();
        return;
    }
    WORD wSub = pMsg->ReadForwardOnly<WORD>();
    if (wSub == 0xC05)
    {
        DWORD dwID = pMsg->ReadForwardOnly<DWORD>();
        WORD wRegion = 0;
        float fX = 0, fY = 0, fZ = 0;
        pMsg->Read(wRegion);
        pMsg->Read(fX);
        pMsg->Read(fY);
        pMsg->Read(fZ);
        CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(SHARD_MSG_RELAY_TO_CLIENTS);
        WriteWord(pOut, 0x300C);
        WriteWord(pOut, 0xC05);
        pOut->WriteBytes(&dwID, 4);
        pOut->WriteBytes(&wRegion, 2);
        pOut->WriteBytes(&fX, 4);
        pOut->WriteBytes(&fY, 4);
        pOut->WriteBytes(&fZ, 4);
        BroadcastToGameServers(pOut, 0);
    }
    else if (wSub == 0xC06)
    {
        DWORD dwID = pMsg->ReadForwardOnly<DWORD>();
        std::string str;
        Msg_ReadString(pMsg, str);
        CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(SHARD_MSG_RELAY_TO_CLIENTS);
        WriteWord(pOut, 0x300C);
        WriteWord(pOut, 0xC06);
        pOut->WriteBytes(&dwID, 4);
        Msg_WriteString(pOut, str.c_str());
        BroadcastToGameServers(pOut, 0);
    }
    else if (wSub == 0xC16)
    {
        std::string str;
        Msg_ReadString(pMsg, str);
        CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(SHARD_MSG_RELAY_TO_CLIENTS);
        WriteWord(pOut, 0x300C);
        WriteWord(pOut, 0xC16);
        Msg_WriteString(pOut, str.c_str());
        BroadcastToGameServers(pOut, 0);
    }
}

void CMainProcess::RelayGMCommand(CMsg* pMsg)
{
    DWORD dwSession = pMsg->m_dwSessionID;
    DWORD dwGM = pMsg->ReadForwardOnly<DWORD>();
    WORD wCommand = pMsg->ReadForwardOnly<WORD>();
    std::string strName;
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(0x780B);
    pOut->WriteBytes(&dwSession, 4);
    pOut->WriteBytes(&dwGM, 4);
    pOut->WriteBytes(&wCommand, 2);
    DWORD dwTarget = 0;
    switch (wCommand)
    {
    case 1:
    case 3:
    case 8:
        {
            Msg_ReadString(pMsg, strName);
            CUser* pUser = GetSingleton_CClientManager()->FindUserByCharName(strName);
            if (!pUser)
                break;
            Msg_WriteString(pOut, strName.c_str());
            dwTarget = pUser->m_LoginInfo.dwGameServerSession;
            break;
        }
    case 10:
        {
            BYTE b = pMsg->ReadForwardOnly<BYTE>();
            pOut->WriteBytes(&b, 1);
            BroadcastToGameServers(pOut, 0);
            return;
        }
    case 17:
        {
            std::string strTarget;
            WORD wRegion = 0;
            BYTE abPos[12];
            DWORD dwParam = MAKELONG(1, 1);
            Msg_ReadString(pMsg, strTarget);
            pMsg->Read(wRegion);
            pMsg->ReadBytes(abPos, 12);
            pMsg->Read(dwParam);
            CUser* pUser = GetSingleton_CClientManager()->FindUserByCharName(strTarget);
            if (pUser && pUser->GetState() == USER_STATE_IN_GAME)
            {
                Msg_WriteString(pOut, strTarget.c_str());
                pOut->WriteBytes(&wRegion, 2);
                pOut->WriteBytes(abPos, 12);
                pOut->WriteBytes(&dwParam, 4);
                dwTarget = pUser->m_LoginInfo.dwGameServerSession;
            }
            break;
        }
    case 18:
        {
            DWORD dwGuildID = 0;
            WORD wRegion = 0;
            BYTE abPos[12];
            pMsg->Read(dwGuildID);
            pMsg->Read(wRegion);
            pMsg->ReadBytes(abPos, 12);
            if (!Asserted(g_pGuildManager)->FindGuild(dwGuildID))
                break;
            pOut->WriteBytes(&dwGuildID, 4);
            pOut->WriteBytes(&wRegion, 2);
            pOut->WriteBytes(abPos, 12);
            BroadcastToGameServers(pOut, 0);
            return;
        }
    case 31:
        {
            std::string str;
            Msg_ReadString(pMsg, str);
            Msg_WriteString(pOut, str.c_str());
            BroadcastToGameServers(pOut, 0);
            return;
        }
    case 33:
        pMsg->ReadForwardOnly<BYTE>();
        break;
    default:
        break;
    }
    if (dwTarget)
    {
        if (dwTarget == (DWORD)-1)
        {
            BroadcastToGameServers(pOut, 0);
            return;
        }
        g_pBSNet->SendMsg(dwTarget, pOut);
    }
    g_pBSNet->ReleaseMsg(pOut);
}

void CMainProcess::RelayChat(CMsg* pMsg)
{
    BYTE byType = pMsg->ReadForwardOnly<BYTE>();
    if (byType == 2)
    {
        DWORD dwID = 0;
        BYTE byParam = 0;
        std::string strTarget;
        std::string strSender;
        std::string strText;
        pMsg->Read(dwID);
        pMsg->Read(byParam);
        Msg_ReadString(pMsg, strTarget);
        Msg_ReadString(pMsg, strSender);
        Msg_ReadString(pMsg, strText);
        CUser* pUser = GetSingleton_CClientManager()->FindUserByCharName(strTarget);
        WORD wResult;
        if (pUser)
        {
            DWORD dwTarget = pUser->m_LoginInfo.dwGameServerSession;
            CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
            pOut->SetOpcode(SHARD_MSG_RELAY_TO_CLIENTS);
            DWORD dwJID = pUser->m_LoginInfo.dwJID;
            WriteWord(pOut, 0x7025);
            WriteByte(pOut, 2);
            pOut->WriteBytes(&dwJID, 4);
            Msg_WriteString(pOut, strSender.c_str());
            Msg_WriteString(pOut, strText.c_str());
            g_pBSNet->SendMsg(dwTarget, pOut);
            g_pBSNet->ReleaseMsg(pOut);
            wResult = 1;
        }
        else
        {
            wResult = 3;
        }
        CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
        pReply->SetOpcode(SHARD_MSG_RELAY_TO_CLIENTS);
        WriteWord(pReply, 0xB025);
        WriteByte(pReply, 2);
        pReply->WriteBytes(&wResult, 2);
        pReply->WriteBytes(&dwID, 4);
        pReply->WriteBytes(&byParam, 1);
        g_pBSNet->SendMsg(pMsg->m_dwSessionID, pReply);
        g_pBSNet->ReleaseMsg(pReply);
    }
    else if (byType == 6)
    {
        std::string strSender;
        std::string strText;
        Msg_ReadString(pMsg, strSender);
        Msg_ReadString(pMsg, strText);
        CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(SHARD_MSG_RELAY_TO_CLIENTS);
        WriteWord(pOut, 0x7025);
        WriteByte(pOut, 6);
        Msg_WriteString(pOut, strSender.c_str());
        Msg_WriteString(pOut, strText.c_str());
        BroadcastToGameServers(pOut, 0);       // releases the message
    }
    else if (byType == 7)
    {
        std::string strText;
        Msg_ReadString(pMsg, strText);
        CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
        pOut->SetOpcode(SHARD_MSG_RELAY_TO_CLIENTS);
        WriteWord(pOut, 0x7025);
        WriteByte(pOut, 7);
        Msg_WriteString(pOut, strText.c_str());
        BroadcastToGameServers(pOut, 0);
    }
    else
    {
        BSAssertFail();
    }
}

// 0xB80B {DWORD session, DWORD, WORD command, ...}: the answer of a GM command, sent as 0xB808
// {0xB010, ...} to the session that asked.
void CMainProcess::OnMsg_B80B(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwTarget = pMsg->ReadForwardOnly<DWORD>();
    DWORD dwGM = pMsg->ReadForwardOnly<DWORD>();
    WORD wCommand = pMsg->ReadForwardOnly<WORD>();
    CMsg* pOut = g_pBSNet->AllocMsg(FALSE);
    pOut->SetOpcode(SHARD_MSG_RELAY_TO_CLIENTS);
    WriteWord(pOut, 0xB010);
    pOut->WriteBytes(&dwGM, 4);
    pOut->WriteBytes(&wCommand, 2);
    if (wCommand == 1)
    {
        std::string str;
        Msg_ReadString(pMsg, str);
        Msg_WriteString(pOut, str.c_str());
        // Sent like the position commands (0x4116ee joins the send at 0x411757).
        g_pBSNet->SendMsg(dwTarget, pOut);
    }
    else if (wCommand == 8 || wCommand == 31)
    {
        WORD wRegion = 0;
        float fX = 0, fY = 0, fZ = 0;
        WORD wWorld = 0;
        pMsg->Read(wRegion);
        pMsg->Read(fX);
        pMsg->Read(fY);
        pMsg->Read(fZ);
        pMsg->Read(wWorld);
        pOut->WriteBytes(&wRegion, 2);
        pOut->WriteBytes(&fX, 4);
        pOut->WriteBytes(&fY, 4);
        pOut->WriteBytes(&fZ, 4);
        pOut->WriteBytes(&wWorld, 2);
        g_pBSNet->SendMsg(dwTarget, pOut);
    }
    g_pBSNet->ReleaseMsg(pOut);
}

// ---------------------------------------------------------------------------------------------
// Admin query jobs (0x4001 .. 0x401F, UserCertifier_AllocJob_*)

void CMainProcess::StartAdminQueryJob(AQ_Base* pJob, WORD wOpcode, CMsg* pMsg, DWORD dwRelayID)
{
    if (pJob->ReadRequest(pMsg, dwRelayID))
    {
        GetSingleton_CMainProcess()->SendOverlapJob(pJob, m_pOverlapProcessTask);
        return;
    }
    pJob->OnInitFailed((WORD)(wOpcode | 0x8000));
    pJob->ReturnToPool();
}

#define SHARD_AQ_HANDLER(op, cls)                                                           \
    void CMainProcess::OnMsg_##op(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)          \
    {                                                                                       \
        StartAdminQueryJob(cls::Alloc(), 0x##op, pMsg, dwRelayID);                          \
    }

SHARD_AQ_HANDLER(4001, AQ_LogSelector)
SHARD_AQ_HANDLER(4002, AQ_CharDataSelector)
SHARD_AQ_HANDLER(4005, AQ_Statistics)
SHARD_AQ_HANDLER(4007, AQ_CharDataEditor)
SHARD_AQ_HANDLER(4008, AQ_UserDataSelector)
SHARD_AQ_HANDLER(400C, AQ_TrijobRanking)
SHARD_AQ_HANDLER(400E, AQ_SiegeLogSelector)
SHARD_AQ_HANDLER(4010, AQ_SiegeDataSelector)
SHARD_AQ_HANDLER(401F, AQ_SiegeDataUpdater)
