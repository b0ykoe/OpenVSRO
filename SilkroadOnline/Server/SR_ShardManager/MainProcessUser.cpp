// CMainProcess: the login sequence (agent server <-> shard manager <-> game server) and the
// character lobby (0x7007).

#include "SR_ShardManager/MainProcess.h"

#include "BSNet/IBSNet.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_ShardManager/Guild.h"
#include "SR_ShardManager/TrainingCamp.h"
#include "SR_ShardManager/Messenger.h"
#include "SR_ShardManager/GameWorld.h"
#include "SR_ShardManager/ShardMaintainer.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_ShardManager/ShardData.h"
#include "BSLib/Util/DateTimeUtil.h"

using namespace ServerFramework;

extern IBSNet* g_pBSNet;

// The GlobalManager body of this server's division.
static WORD GlobalManagerID()
{
    return g_pSelfBody->pDivision->wGlobalManagerID;
}

static void WriteByte(CMsg* pMsg, BYTE b)
{
    pMsg->WriteBytes(&b, 1);
}

// The trailing DWORD (JID) the agent appends to the packets of a client.
static DWORD PopTrailingJID(CMsg* pMsg)
{
    DWORD dwJID = 0;
    pMsg->m_bReadForward = 0;
    pMsg->Read(dwJID);
    pMsg->m_bReadForward = 1;
    return dwJID;
}

template <class T>
static T* Asserted(T* p)
{
    if (!p)
        BSAssertFail();
    return p;
}

static CGameWorldMgr* GameWorldMgr()
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    return g_pGameWorldMgr;
}

// ---------------------------------------------------------------------------------------------
// Login

void CMainProcess::OnMsg_6204(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    WORD wResult = GetSingleton_CClientManager()->OnPrepareUser(pMsg, &dwJID);
    if (wResult == SHARD_RESULT_OK)
    {
        GetSingleton_CClientManager()->FindUserByJID(dwJID);
        CMsg* pReq = g_pBSNet->AllocMsg(FALSE);
        pReq->SetOpcode(SHARD_MSG_USER_INFO_REQ);
        pReq->WriteBytes(&dwJID, 4);
        RelayMsgToBody_6008(this, pReq, GlobalManagerID(), 0, 0, dwRelayID);
        return;
    }
    BYTE byError = 0;
    switch (wResult)
    {
    case SHARD_ERR_PREPARE_DUPLICATED:
        byError = 2;
        break;
    case SHARD_ERR_PREPARE_CREATE:
        byError = 1;
        break;
    case SHARD_ERR_PREPARE_MAX_USER:
        byError = 3;
        break;
    default:
        LogPrintf(0x2000001, "PrepareUserLogin failed!!! Error[%d] JID[%d]", wResult, dwJID);
        BSAssertFail();
        break;
    }
    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(SHARD_MSG_PREPARE_USER_ACK);
    WriteByte(pReply, 2);
    WriteByte(pReply, byError);
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
}

void CMainProcess::OnMsg_6205(CMsg* pMsg, DWORD dwRelayID, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    pMsg->Read(dwJID);
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (pUser)
        DisconnectUser(dwJID, pUser->GetState() != USER_STATE_IN_GAME ? 5 : 1);
    CMsg* pReply = g_pBSNet->AllocMsg(FALSE);
    pReply->SetOpcode(SHARD_MSG_USER_LOGOUT_ACK);
    SendRelayReply(pMsg->m_dwSessionID, dwRelayID, pReply);
}

WORD CMainProcess::EnterGameWorld(CUser* pUser, const char* pszCharName, BYTE byMode,
                                  CMsg* pExtra)
{
    // 0x40e6b0: 2 without user; 0x402 when the game server is not reachable, else 0x401.
    if (!pUser)
        return 2;
    WORD wResult = SHARD_RESULT_OK;
    if (!GetSingleton_CClientManager()->RegisterCharacter(pUser, pszCharName, byMode, pExtra,
                                                         &wResult))
        return wResult;
    pUser->m_dwState = USER_STEP_PREPARE;
    pUser->m_dwStateTime = 0;
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(SHARD_MSG_ENTER_GAME_REQ);
    pMsg->WriteBytes(&byMode, 1);
    pUser->m_LoginInfo.Write(pMsg);
    if (pExtra)
        pMsg->CopyPayloadFrom(pExtra, 1);
    if (byMode == 2 || byMode == 3)
    {
        DWORD dw = pUser->m_PartyMember.m_dwPartyID;
        pMsg->WriteBytes(&dw, 4);
        dw = pUser->m_dwMatchEntryID;
        pMsg->WriteBytes(&dw, 4);
    }
    if (!SendToServerBody(pMsg, pUser->m_LoginInfo.wGameServerBodyID, pUser->m_LoginInfo.dwJID))
    {
        DisconnectUser(pUser->m_LoginInfo.dwJID, 0xFF);
        return 0x402;
    }
    return SHARD_RESULT_OK;
}

void CMainProcess::OnMsg_7001(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = PopTrailingJID(pMsg);
    std::string strName;
    std::string strFound;
    CMsg msgExtra;
    DWORD dwCharID = 0;
    WORD wResult;
    Msg_ReadString(pMsg, strName);
    if (strName.size())
    {
        CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
        if (pUser)
        {
            if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
            {
                LogPrintf(0x2000001,
                          "Query injection attacker? JID: %d, Account: %s, CharName: %s, "
                          "FindWord: %s",
                          dwJID, pUser->m_LoginInfo.strAccountID.c_str(), strName.c_str(),
                          strFound.c_str());
                wResult = SHARD_ERR_INVALID_NAME;
            }
            else
            {
                CCharacter* pChar = pUser->FindCharacterByName(strName.c_str());
                if (!pChar)
                {
                    wResult = SHARD_ERR_NO_CHARACTER;
                }
                else if (pChar->m_pRecord->Deleted)
                {
                    wResult = SHARD_ERR_INVALID_NAME;
                }
                else
                {
                    dwCharID = pChar->m_pRecord->CharID;
                    if (pUser->m_dwState)
                    {
                        wResult = SHARD_ERR_BUSY;
                    }
                    else
                    {
                        msgExtra.Reset(0);
                        DWORD dwZero = 0;
                        WriteByte(&msgExtra, 1);
                        msgExtra.WriteBytes(&dwZero, 4);
                        wResult = EnterGameWorld(pUser, strName.c_str(), 1, &msgExtra);
                        if (wResult == SHARD_RESULT_OK)
                        {
                            g_pMessengerMgr->OnCharLogin(pUser);
                            DB_AddLogChar(dwCharID, 0, 0, 4, pUser->m_LoginInfo.dw018);
                            return;
                        }
                    }
                }
            }
        }
        else
        {
            wResult = SHARD_ERR_NO_USER;
        }
        if (pUser)
        {
            CMsg* pReply = Msg_Build2209(SHARD_MSG_SELECT_CHAR_ACK,
                                         pUser->m_LoginInfo.dwClientSessionID);
            WriteByte(pReply, 2);
            pReply->WriteBytes(&wResult, 2);
            g_pBSNet->SendMsg(pMsg->m_dwSessionID, pReply);
            g_pBSNet->ReleaseMsg(pReply);
            DisconnectUser(dwJID, 6);
        }
    }
    else
    {
        LogPrintf(0x2000001, "There's someone trying login with empty char-name");
        wResult = SHARD_ERR_INVALID_NAME;
    }
    DB_AddLogChar(dwCharID, dwJID, 0, 5, wResult << 16);
}

void CMainProcess::OnMsg_B002(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return;
    DWORD dwState = pUser->m_dwState;
    if (dwState != USER_STEP_PREPARE)
    {
        LogPrintf(0, "OnSR_PREPARE_USER_ACK() - login sequence of [%s] is broken. will be "
                     "banned [desired: %d, cur_state: %d]",
                  pUser->m_LoginInfo.strCharName.c_str(), 1, HIWORD(dwState));
        DisconnectUser(dwJID, 0xFF);
        return;
    }
    if (pMsg->ReadForwardOnly<BYTE>() != 1)
    {
        BYTE byError = pMsg->ReadForwardOnly<BYTE>();
        LogPrintf(0, "OnSR_PREPARE_USER_ACK() - An error returned from GAMESERVER "
                     "[%s >> error_code: %d]",
                  pUser->m_LoginInfo.strCharName.c_str(), byError);
        DisconnectUser(dwJID, 6);
        return;
    }
    if (pUser->m_LoginInfo.dw150 == pUser->m_LoginInfo.dwGameServerSession)
    {
        SendSwitchSession(pUser);
        return;
    }
    pUser->m_dwState = USER_STEP_SWITCH;
    pUser->m_dwStateTime = 0;
    CMsg* pReq = g_pBSNet->AllocMsg(FALSE);
    pReq->SetOpcode(SHARD_MSG_SWITCH_SESSION_REQ);
    DWORD dwSession = pUser->m_LoginInfo.dwClientSessionID;
    WORD wBody = pUser->m_LoginInfo.wGameServerBodyID;
    pReq->WriteBytes(&dwSession, 4);
    pReq->WriteBytes(&dwJID, 4);
    pReq->WriteBytes(&wBody, 2);
    if (!SendToServerBody(pReq, pUser->m_LoginInfo.wAgentBodyID, pUser->m_LoginInfo.dwJID))
    {
        LogPrintf(0, "OnSR_PREPARE_USER_ACK() - can't send switching session request to agent "
                     "server!");
        DisconnectUser(dwJID, 0xFF);
    }
}

void CMainProcess::OnMsg_B003(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return;
    DWORD dwState = pUser->m_dwState;
    if (dwState != USER_STEP_ENTER)
    {
        // The answer of a disconnected user is not processed (the original goes on).
        LogPrintf(0, "OnSR_PREPARE_USER_ACK() - login sequence of [%s] is broken. will be "
                     "banned [desired: %d, cur_state: %d]",
                  pUser->m_LoginInfo.strCharName.c_str(), 2, HIWORD(dwState));
        DisconnectUser(dwJID, 0xFF);
        return;
    }
    if (pMsg->ReadForwardOnly<BYTE>() != 1)
    {
        GameWorldMgr()->CancelReservation(pUser);
        BYTE byError = pMsg->ReadForwardOnly<BYTE>();
        LogPrintf(0, "OnSR_ENTERGAME_ACK() - An error returned from GAMESERVER "
                     "[%s >> error_code: %d]",
                  pUser->m_LoginInfo.strCharName.c_str(), byError);
        DisconnectUser(dwJID, 6);
        return;
    }
    pUser->m_dwState = USER_STATE_IN_GAME;
    pUser->m_dwStateTime = 0;
    if (GameWorldMgr()->EnterWorld(pUser, pUser->GetGameWorldID()) != 1)
    {
        DisconnectUser(pUser->m_LoginInfo.dwJID, 6);
        return;
    }
    if (pUser->m_dwGuildID)
    {
        CGuild* pGuild = Asserted(g_pGuildManager)->FindGuildT(pUser->m_dwGuildID);
        if (pGuild)
            pGuild->RefreshMemberStatus(pUser->m_LoginInfo.dwCharID, 2, 0, pUser);
    }
    if (pUser->m_dwTrainingCampID)
    {
        CTrainingCamp* pCamp =
            Asserted(g_pTrainingCampManager)->FindTrainingCamp(pUser->m_dwTrainingCampID);
        if (pCamp)
            pCamp->RefreshMemberStatus(pUser->m_LoginInfo.dwCharID, 1, 0, pUser);
    }
    if (!g_pMessengerMgr)
        BSAssertFail();
    g_pMessengerMgr->SendFriendLoggedOut(pUser);
    BYTE byPlayTime = 0;
    pMsg->Read(byPlayTime);
    if (byPlayTime == 1)
    {
        CMsg* pReq = g_pBSNet->AllocMsg(FALSE);
        pReq->SetOpcode(SHARD_MSG_START_PLAYTIME);
        pReq->WriteBytes(&dwJID, 4);
        RelayMsgToBody_6008(this, pReq, GlobalManagerID(), 0, 0, dwJID);
        pUser->NotifyStartPlayTime();
        pUser->SendPlayTime();
    }
    else if (byPlayTime == 2)
    {
        pUser->SendPlayTime();
    }
}

void CMainProcess::OnMsg_7005(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = pMsg->ReadForwardOnly<DWORD>();
    BYTE byType = pMsg->ReadForwardOnly<BYTE>();
    if (byType >= 2 && byType <= 3)
    {
        CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
        if (pUser)
        {
            GameWorldMgr()->OnUserLogout(pUser);
            if (EnterGameWorld(pUser, NULL, byType, pMsg) != SHARD_RESULT_OK)
                DisconnectUser(dwJID, 6);
        }
        return;
    }
    if (byType == 4)
    {
        CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
        GameWorldMgr()->CancelReservation(pUser);
        DisconnectUser(dwJID, 6);
        return;
    }
    LogPrintf(0x2000001, "OnSR_LOGOUT_REQ() - Unknown Migration Type is requested from "
                         "GAMESERVER! [JID[%d] >> migration: %d]",
              dwJID, byType);
    DisconnectUser(dwJID, 0xFF);
}

void CMainProcess::OnMsg_B004(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID;
    BYTE byResult;
    pMsg->Read(dwJID);
    pMsg->Read(byResult);
}

void CMainProcess::OnMsg_231F(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    WORD wFlag = pMsg->ReadForwardOnly<WORD>();
    GetSingleton_CClientManager()->SetPlayTimeFlag(wFlag);
}

// ---------------------------------------------------------------------------------------------
// Character lobby

void CMainProcess::SendCharLobbyAck(DWORD dwClientSession, DWORD dwAgentSession, BYTE byAction,
                                    WORD wResult)
{
    if (!dwAgentSession || !dwClientSession)
        return;
    CMsg* pMsg = Msg_Build2209(SHARD_MSG_CHAR_LOBBY_ACK, dwClientSession);
    pMsg->WriteBytes(&byAction, 1);
    if (wResult == SHARD_RESULT_OK)
    {
        WriteByte(pMsg, 1);
    }
    else
    {
        WriteByte(pMsg, 2);
        pMsg->WriteBytes(&wResult, 2);
    }
    g_pBSNet->SendMsg(dwAgentSession, pMsg);
    g_pBSNet->ReleaseMsg(pMsg);
}

void CMainProcess::OnMsg_7007(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = PopTrailingJID(pMsg);
    BYTE byAction = 0;
    pMsg->Read(byAction);
    WORD wResult;
    switch (byAction)
    {
    case 1:
        wResult = OnCharLobbyCreate(dwJID, pMsg);
        break;
    case 2:
        wResult = OnCharLobbyList(dwJID, pMsg);
        break;
    case 3:
        wResult = OnCharLobbyDelete(dwJID, pMsg);
        break;
    case 4:
        wResult = OnCharLobbyCheckName(dwJID, pMsg);
        break;
    case 5:
        wResult = OnCharLobbyRestore(dwJID, pMsg);
        break;
    default:
        BSAssertFail();
        return;
    }
    if (wResult != SHARD_RESULT_OK)
    {
        CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
        if (pUser)
            SendCharLobbyAck(pUser->m_LoginInfo.dwClientSessionID, pMsg->m_dwSessionID,
                             byAction, wResult);
    }
}

WORD CMainProcess::OnCharLobbyList(DWORD dwJID, CMsg* pMsg)
{
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return SHARD_ERR_NO_USER;
    if (pUser->m_dwState)
        return SHARD_ERR_BUSY;
    CMsg* pReply = Msg_Build2209(SHARD_MSG_CHAR_LOBBY_ACK, pUser->m_LoginInfo.dwClientSessionID);
    WriteByte(pReply, 2);
    WriteByte(pReply, 1);
    // CharLobby_WriteCharListByJID (0x404b80)
    CUser* pListUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (pListUser)
        pListUser->WriteCharList(pReply);
    g_pBSNet->SendMsg(pMsg->m_dwSessionID, pReply);
    g_pBSNet->ReleaseMsg(pReply);
    return SHARD_RESULT_OK;
}

BOOL CMainProcess::IsValidCharName(const std::string& strName)
{
    if (strName.find(" ", 0, 1) != std::string::npos)
        return FALSE;
    std::string strFound;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
        return FALSE;
    return m_StringCheck.IsAllowedName(strName);
}

WORD CMainProcess::CheckCharNameAvailable(const char* pszName)
{
    if ((unsigned)(lstrlenA(pszName) - 2) > 10)
        return 0x40C;
    std::string strName(pszName);
    if (!IsValidCharName(strName))
        return 0x40D;
    GetSingleton_CClientManager();
    // A taken name answers 0x410 (0x40f3a1).
    if (DB_IsExistingCharName(pszName))
        return 0x410;
    return SHARD_RESULT_OK;
}

// CharLobby_SendCreateResult (0x40f600)
static void SendCreateResult(WORD wResult, CUser* pUser)
{
    if (!pUser)
        return;
    if (wResult == SHARD_RESULT_OK)
    {
        GetSingleton_CClientManager();
        // CUser_CreateCharacter_Checked (0x404b70)
        if (!pUser->CreateCharacter())
            wResult = SHARD_ERR_CREATE_FAILED;
    }
    pUser->m_dwState = 0;
    pUser->m_dwStateTime = 0;
    CMainProcess::SendCharLobbyAck(pUser->m_LoginInfo.dwClientSessionID,
                                   pUser->m_LoginInfo.dwAgentSessionID, 1, wResult);
}

WORD CMainProcess::OnCharLobbyCreate(DWORD dwJID, CMsg* pMsg)
{
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return SHARD_ERR_NO_USER;
    WORD wResult;
    if (pUser->m_dwState)
    {
        wResult = SHARD_ERR_BUSY;
    }
    else
    {
        int nCount = GetSingleton_CClientManager()->GetCharCountByJID(dwJID);
        if (nCount == -1)
        {
            wResult = SHARD_ERR_NO_USER;
        }
        else if (nCount >= 4)
        {
            wResult = SHARD_ERR_TOO_MANY_CHARS;
        }
        else
        {
            sCharCreateData* pData = new sCharCreateData;
            pData->Read(pMsg);
            if (!(CReferenceData::GetInstance()->m_RefCharGen).ValidateNewCharacter((int)pData->dwRefObjID, (const int*)pData->adwItem))
                wResult = SHARD_ERR_INVALID_CREATE_DATA;
            else if (!pData->GetField30())
                wResult = SHARD_ERR_NO_CREATE_DATA;
            else
            {
                wResult = CheckCharNameAvailable(pData->GetName().c_str());
                if (wResult == SHARD_RESULT_OK)
                {
                    if (pUser->m_pCreateData)
                    {
                        delete pUser->m_pCreateData;
                        pUser->m_pCreateData = NULL;
                    }
                    pUser->m_pCreateData = pData;
                    CMsg* pReq = g_pBSNet->AllocMsg(FALSE);
                    pReq->SetOpcode(SHARD_MSG_CHAR_CREATE_REQ);
                    pReq->WriteBytes(&g_pSelfBody->pShard->wID, 2);
                    pReq->WriteBytes(&dwJID, 4);
                    Msg_WriteString(pReq, pData->GetName().c_str());
                    RelayMsgToBody_6008(this, pReq, GlobalManagerID(), 0, 0, dwJID);
                }
                else
                {
                    // A name that is not available frees the create data (the original leaks
                    // it).
                    delete pData;
                }
                // BUG(SM-403): the error is acknowledged here and again by OnMsg_7007.
                SendCreateResult(wResult, pUser);
                return wResult;
            }
            delete pData;
        }
    }
    pUser->m_dwState = 0;
    pUser->m_dwStateTime = 0;
    return wResult;
}

WORD CMainProcess::OnCharLobbyDelete(DWORD dwJID, CMsg* pMsg)
{
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return SHARD_ERR_NO_USER;
    if (pUser->m_dwState)
        return SHARD_ERR_BUSY;
    if (!g_pShardMaintainer)
        BSAssertFail();
    CTask* pTask = (CTask*)Asserted(g_pShardMaintainer)->GetOwner();
    if (!pTask)
        return SHARD_ERR_INVALID_NAME;
    std::string strName;
    Msg_ReadString(pMsg, strName);
    if (!strName.size())
        return 0x408;
    std::string strFound;
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
        return 0x408;
    CCharacter* pChar = pUser->FindCharacterByName(strName.c_str());
    if (!pChar)
        return SHARD_ERR_NO_CHARACTER;
    DWORD dwCharID = pChar->m_pRecord->CharID;
    if (GetSingleton_CGuildManager()->IsMemberMaster(pChar->m_pRecord->GuildID, dwCharID) == 1)
        return SHARD_ERR_INVALID_NAME;
    CTrainingCampCommon* pCamp =
        Asserted(g_pTrainingCampManager)->FindCamp(pUser->m_dwTrainingCampID);
    if (pCamp && pCamp->IsMemberLeader(pChar->m_pRecord->CharID))
        return SHARD_ERR_INVALID_NAME;
    if (!GetSingleton_CClientManager()->DeleteCharTemporal(dwJID, strName.c_str()))
        return SHARD_ERR_INVALID_NAME;
    // The _DeletedChar row (table 0x10) for the shard maintainer: CharID (no update group), JID
    // (group 2) and the local time.
    CDBTable* pDeletedTable = GetSingleton_CShardDB()->GetTable(0x10);
    CInstanceDeletedChar* pRow = static_cast<CInstanceDeletedChar*>(pDeletedTable->CreateRecord());
    DBRecord_SetColumn(pRow, *pRow->GetTableInfo(), pRow->CharID, (int)dwCharID, 0);
    DBRecord_SetColumn(pRow, *pRow->GetTableInfo(), pRow->UserJID, (int)dwJID, 2);
    GM_GetLocalTimestamp(&pRow->DeletedDate);
    CMsg* pReq = g_pBSNet->AllocMsg(FALSE);
    pReq->SetOpcode(SHARD_MSG_DELETED_CHAR);
    WORD wType = 4;
    pReq->WriteBytes(&wType, 2);
    pReq->WritePointer(pRow);
    pTask->m_pQueue->Push(pReq);
    SendCharLobbyAck(pUser->m_LoginInfo.dwClientSessionID, pUser->m_LoginInfo.dwAgentSessionID,
                     3, SHARD_RESULT_OK);
    return SHARD_RESULT_OK;
}

WORD CMainProcess::OnCharLobbyCheckName(DWORD dwJID, CMsg* pMsg)
{
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return SHARD_ERR_NO_USER;
    if (pUser->m_dwState)
        return SHARD_ERR_BUSY;
    std::string strName;
    Msg_ReadString(pMsg, strName);
    WORD wResult = CheckCharNameAvailable(strName.c_str());
    if (wResult == SHARD_RESULT_OK)
        SendCharLobbyAck(pUser->m_LoginInfo.dwClientSessionID,
                         pUser->m_LoginInfo.dwAgentSessionID, 4, SHARD_RESULT_OK);
    return wResult;
}

// CharLobby_GetCharRestoreInfo_404BD0: the ID of the deleted character of that name.
static BOOL GetCharRestoreInfo(DWORD dwJID, const char* pszName, DWORD* pdwCharID)
{
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
    {
        BSAssertFail();
        return FALSE;
    }
    *pdwCharID = 0;
    CCharacter* pChar = pUser->FindCharacterByName(pszName);
    if (pChar && pChar->m_pRecord->Deleted)
    {
        *pdwCharID = pChar->m_pRecord->CharID;
        return TRUE;
    }
    return FALSE;
}

WORD CMainProcess::OnCharLobbyRestore(DWORD dwJID, CMsg* pMsg)
{
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return SHARD_ERR_NO_USER;
    if (pUser->m_dwState)
        return SHARD_ERR_BUSY;
    std::string strName;
    std::string strFound;
    Msg_ReadString(pMsg, strName);
    if (GetSingleton_CShardDB()->CheckSqlInjection(strName, strFound) == 1)
        return SHARD_ERR_NO_USER;
    DWORD dwCharID = 0;
    // No deleted character of that name: 0x419 (0x40fe51).
    if (!GetCharRestoreInfo(dwJID, strName.c_str(), &dwCharID))
        return 0x419;
    if (!g_pShardMaintainer)
        BSAssertFail();
    CTask* pTask = (CTask*)Asserted(g_pShardMaintainer)->GetOwner();
    if (!pTask)
        return SHARD_ERR_INVALID_NAME;
    pUser->m_dwState = USER_STEP_RESTORE;
    pUser->m_dwStateTime = 0;
    CMsg* pReq = g_pBSNet->AllocMsg(FALSE);
    pReq->SetOpcode(SHARD_MSG_DELETED_CHAR);
    WORD wType = 2;
    pReq->WriteBytes(&wType, 2);
    DWORD dw = pUser->m_LoginInfo.dwJID;
    pReq->WriteBytes(&dw, 4);
    pReq->WriteBytes(&dwCharID, 4);
    dw = pUser->m_LoginInfo.dw018;
    pReq->WriteBytes(&dw, 4);
    pTask->m_pQueue->Push(pReq);
    return SHARD_RESULT_OK;
}
