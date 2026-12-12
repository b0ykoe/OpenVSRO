// CMainProcess: the shard integration renames, the forwarders to the game world, flag world,
// battle arena, siege fortress and server event managers, and the temple requests.

#include "SR_ShardManager/MainProcess.h"

#include "BSLib/Util/TimeSpan.h"
#include "BSNet/IBSNet.h"
#include "ServerFramework/ServerBody.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_ShardManager/Guild.h"
#include "SR_ShardManager/GameWorld.h"
#include "SR_ShardManager/FlagWorld.h"
#include "SR_ShardManager/BattleArena.h"
#include "SR_ShardManager/ServerEventMgr.h"
#include "SR_ShardManager/SiegeFortress.h"
#include "SR_ShardManager/AssociationReputation.h"
#include "SR_ShardManager/MainProcessWorld1.h"
#include "SR_ShardManager/AdminQueryJobs.h"
#include "SR_ShardManager/ShardTempleGate.h"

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

enum
{
    SHARD_MSG_RENAME_REQ    = 0x7450,   // BYTE type, ..., DWORD JID (trailing)
    SHARD_MSG_RENAME_ACK    = 0xB450,   // BYTE type, {1} or {2, WORD error}
    SHARD_MSG_CHAR_RENAMED  = 0x6210,   // to the GlobalManager

    RENAME_CHAR             = 1,
    RENAME_GUILD            = 2,
    RENAME_CHECK_GUILD_NAME = 3,

    // CGuildManager::IsValidGuildName
    GUILD_NAME_TOO_SHORT    = 0x4C18,
    GUILD_NAME_TOO_LONG     = 0x4C19,
    GUILD_NAME_IN_USE       = 0x4C1A,

    // The user waits for the rename job.
    USER_STEP_RENAME        = MAKELONG(USER_STATE_LOBBY, 8),
};

} // namespace

// ---------------------------------------------------------------------------------------------
// Shard integration: renaming a character or a guild whose name carries the '@' of the merge

// 0x7450 {BYTE type, ..., trailing DWORD JID}: 1 character {old, new name}, 2 guild {character,
// new guild name}, 3 checks a guild name. A rename runs as AQ_CharDataEditor2 job; the answer
// is AQ_CharDataEditor2::OnIntegrateResult.
void CMainProcess::OnMsg_7450(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    DWORD dwJID = 0;
    pMsg->m_bReadForward = FALSE;
    pMsg->PopBack(dwJID);
    pMsg->m_bReadForward = TRUE;
    BYTE byType = pMsg->ReadForwardOnly<BYTE>();
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
    if (!pUser)
        return;
    // The error code of the answer shares its variable with the JID.
    DWORD dwError = dwJID;
    switch (byType)
    {
    case RENAME_CHAR:
        {
            std::string strOldName;
            std::string strNewName;
            Msg_ReadString(pMsg, strOldName);
            Msg_ReadString(pMsg, strNewName);
            // BUG(SM-435): without '@' the answer carries the low word of the JID as error.
            if (!Util_StrContainsAtSign(strOldName))
                break;
            WORD wCheck = CheckCharNameAvailable(strNewName.c_str());
            if (wCheck == 0x40C || wCheck == 0x40D)
            {
                dwError = 7;
                break;
            }
            if (wCheck == 0x410)
            {
                dwError = 6;
                break;
            }
            CCharacter* pChar = pUser->FindCharacterByName(strOldName.c_str());
            if (!pChar)
            {
                dwError = 2;
                break;
            }
            AQ_CharDataEditor2* pJob = AQ_CharDataEditor2::Alloc();
            if (!pJob->Init(strNewName, pMsg, dwJID, RENAME_CHAR,
                                         pChar->m_pRecord->CharID, strOldName))
            {
                pJob->ReturnToPool();
                dwError = 2;
                break;
            }
            GetSingleton_CMainProcess()->SendOverlapJob(
                reinterpret_cast<COverlapJob_Local*>(pJob), m_pOverlapProcessTask);
            pUser->m_dwState = USER_STEP_RENAME;
            pUser->m_dwStateTime = 0;
            return;
        }
    case RENAME_GUILD:
        {
            std::string strOldName;
            std::string strNewName;
            std::string strCharName;
            Msg_ReadString(pMsg, strCharName);
            dwError = 2;
            if (!CheckCharNameAvailable(strCharName.c_str()))
                break;
            CCharacter* pChar = pUser->FindCharacterByName(strCharName.c_str());
            if (!pChar)
                break;
            DWORD dwGuildID = pChar->m_pRecord->GuildID;
            if (!dwGuildID)
                break;
            Asserted(g_pGuildManager);
            CGuild* pGuild = g_pGuildManager->FindGuildT(dwGuildID);
            if (!pGuild)
                break;
            if (!pGuild->IsMemberMaster(pChar->m_pRecord->CharID))
                break;
            pGuild->GetName(strOldName);
            if (!Util_StrContainsAtSign(strOldName))
                break;
            Msg_ReadString(pMsg, strNewName);
            Asserted(g_pGuildManager);
            WORD wCheck = CGuildManager::IsValidGuildName(strNewName.c_str());
            if (wCheck == GUILD_NAME_TOO_SHORT || wCheck == GUILD_NAME_TOO_LONG)
            {
                dwError = 7;
                break;
            }
            if (wCheck == GUILD_NAME_IN_USE)
            {
                dwError = 6;
                break;
            }
            AQ_CharDataEditor2* pJob = AQ_CharDataEditor2::Alloc();
            if (!pJob->Init(strNewName, pMsg, dwJID, RENAME_GUILD, dwGuildID,
                                         strOldName))
            {
                pJob->ReturnToPool();
                break;
            }
            GetSingleton_CMainProcess()->SendOverlapJob(
                reinterpret_cast<COverlapJob_Local*>(pJob), m_pOverlapProcessTask);
            pUser->m_dwState = USER_STEP_RENAME;
            pUser->m_dwStateTime = 0;
            return;
        }
    case RENAME_CHECK_GUILD_NAME:
        {
            std::string strName;
            Msg_ReadString(pMsg, strName);
            Asserted(g_pGuildManager);
            WORD wCheck = CGuildManager::IsValidGuildName(strName.c_str());
            if (wCheck == GUILD_NAME_TOO_SHORT || wCheck == GUILD_NAME_TOO_LONG)
            {
                dwError = 7;
                break;
            }
            if (wCheck == GUILD_NAME_IN_USE)
            {
                dwError = 6;
                break;
            }
            if (wCheck == 1)
            {
                CMsg* pAck = Msg_Build2209(SHARD_MSG_RENAME_ACK,
                                           pUser->m_LoginInfo.dwClientSessionID);
                WriteByte(pAck, byType);
                WriteByte(pAck, 1);
                SendAndRelease(pMsg->m_dwSessionID, pAck);
            }
            return;
        }
    default:
        return;
    }
    CMsg* pAck = Msg_Build2209(SHARD_MSG_RENAME_ACK, pUser->m_LoginInfo.dwClientSessionID);
    WriteByte(pAck, byType);
    WriteByte(pAck, 2);
    pAck->WriteBytes(&dwError, 2);
    SendAndRelease(pMsg->m_dwSessionID, pAck);
}

// ShardIntegrate_OnQueryResult_B450: the end of a rename job (AQ_CharDataEditor2::OnComplete
// with TRUE, OnFail with FALSE). A renamed character goes to the GlobalManager (0x6210) and the
// character list, a renamed guild to the guild manager; the user gets 0xB450.
void AQ_CharDataEditor2::OnIntegrateResult(BOOL bSucceeded)
{
    BYTE byType = m_byType;
    CMsg* pAck = NULL;
    CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(m_dwParam);
    if (pUser)
    {
        pUser->m_dwState = MAKELONG(USER_STATE_LOBBY, 0);
        pUser->m_dwStateTime = 0;
        pAck = Msg_Build2209(SHARD_MSG_RENAME_ACK, pUser->m_LoginInfo.dwClientSessionID);
        WriteByte(pAck, byType);
    }
    if (bSucceeded == 1)
    {
        if (byType == RENAME_CHAR)
        {
            CMsg* pRenamed = AllocMsg(SHARD_MSG_CHAR_RENAMED);
            pRenamed->WriteBytes(&g_pSelfBody->pShard->wID, 2);
            pRenamed->WriteBytes(&m_dwParam, 4);
            Msg_WriteString(pRenamed, m_strNewName.c_str());
            Msg_WriteString(pRenamed, m_strOldName.c_str());
            RelayMsgToBody_6008(GetSingleton_CMainProcess(), pRenamed,
                                g_pSelfBody->pDivision->wGlobalManagerID, 0, 0, 0);
            // The user may be gone (the original looks the character up through NULL).
            CCharacter* pChar = pUser ? pUser->FindCharacterByName(m_strOldName.c_str()) : NULL;
            if (pChar)
                pChar->ApplyRename(m_strNewName);
        }
        else if (byType == RENAME_GUILD)
        {
            Asserted(g_pGuildManager);
            CGuild* pGuild = g_pGuildManager->FindGuildT(m_dwCharID);
            if (pGuild)
                pGuild->Rename(m_strNewName);
        }
        else
        {
            LogPrintf(0x2000000, "unknown query type for shard integrating... [%d]", byType);
            // BUG(SM-436): the answer of the user is neither sent nor released.
            return;
        }
    }
    if (pAck)
    {
        if (bSucceeded)
        {
            WriteByte(pAck, 1);
        }
        else
        {
            WriteByte(pAck, 2);
            WriteByte(pAck, 8);
        }
        SendAndRelease(m_dwSessionID, pAck);
    }
}

// ---------------------------------------------------------------------------------------------
// Forwarders

void CMainProcess::OnMsg_385F(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pSiegeFortressMgr);
    CSiegeFortressMgr::OnMsg_385F(pMsg);
}

void CMainProcess::OnMsg_74B0(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pFlagWorldMgr)->OnMsg_74B0(pMsg);
}

void CMainProcess::OnMsg_B4B7(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pFlagWorldMgr)->OnParticipantLevels(pMsg);
}

void CMainProcess::OnMsg_74D0(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pBattleArenaMgr)->OnMsg_74D0(pMsg);
}

void CMainProcess::OnMsg_B4D1(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pBattleArenaMgr)->OnCheckAndGoAck(pMsg);
}

void CMainProcess::OnMsg_34BB(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    BYTE byFlag = 0xFF;
    pMsg->Read(byFlag);
    UniqueSpawn_BroadcastL3Uniques_34BB(byFlag);
}

void CMainProcess::OnMsg_3CF1(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    Asserted(g_pServerEventMgr)->OnDetectingNotify(pMsg);
}

// CMainProcess_TickServerEventMgr (0x417140): timer of InitGameWorld.
void CMainProcess::TickServerEventMgr()
{
    Asserted(g_pServerEventMgr)->SyncData();
}

// ---------------------------------------------------------------------------------------------
// Temples

// 0x74DB {string temple, BYTE kind, DWORD count}: kind 1 and 3 add to the first, kind 2 to the
// second temple count of the association reputation.
void CMainProcess::OnMsg_74DB(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    std::string strTemple;
    BYTE byKind = 0;
    DWORD dwCount = 0;
    Msg_ReadString(pMsg, strTemple);
    pMsg->Read(byKind);
    pMsg->Read(dwCount);
    if (byKind == 1 || byKind == 3)
        Asserted(g_pAssociationReputationMgr)->AddHunterPoint(strTemple, (int)dwCount);
    else if (byKind == 2)
        Asserted(g_pAssociationReputationMgr)->AddRobberPoint(strTemple, (int)dwCount);
    // The message loop releases the request (the original released it here too).
}

namespace
{

void WriteTempleTime(CMsg* pMsg, CDateTime& dt)
{
    WriteByte(pMsg, (BYTE)dt.GetMonth());
    WriteByte(pMsg, (BYTE)dt.GetDay());
    WriteByte(pMsg, (BYTE)dt.GetHour());
    WriteByte(pMsg, (BYTE)dt.GetMinute());
}

void WriteTempleCounts(CMsg* pMsg, const char* pszTemple)
{
    DWORD dwCount = Asserted(g_pAssociationReputationMgr)->GetHunterPoint(std::string(pszTemple));
    pMsg->WriteBytes(&dwCount, 4);
    dwCount = Asserted(g_pAssociationReputationMgr)->GetRobberPoint(std::string(pszTemple));
    pMsg->WriteBytes(&dwCount, 4);
}

} // namespace

// 0x7CDC: the temple schedule for a game server: 0xBCDC {0, Anubis/Isis state, open and close
// time, counts, Haroeris/Seth state, open and close time, counts}, {1} while a game server of the
// shard is not ready.
void CMainProcess::OnMsg_7CDC(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    CMsg* pAck = AllocMsg(0xBCDC);
    GetSingleton_CMainProcess();
    if (AreAllGameServersReady())
    {
        CDateTime dtOpen;
        CDateTime dtClose;
        WriteByte(pAck, 0);
        if (!TempleOfAnubisAndIsis_QueryNextOpenTime(&dtOpen, &dtClose))
        {
            // BUG(SM-434): the answer is lost and the game server gets nothing.
            LogPrintf(0x2000000,
                      "Temple : Reputation Check Faild ! - CShardSJ_TempleOfAnubisAndIsisGate ");
            return;
        }
        WriteByte(pAck, Asserted(g_pAssociationReputationMgr)->GetAnubisWinner());
        WriteTempleTime(pAck, dtOpen);
        WriteTempleTime(pAck, dtClose);
        WriteTempleCounts(pAck, "TEMPLE_ANUBIS");
        if (!TempleOfHaroerisAndSeth_QueryNextOpenTime(&dtOpen, &dtClose))
        {
            LogPrintf(0x2000000,
                      "Temple : Reputation Check Faild ! - CShardSJ_TempleOfHaroerisGate ");
            return;
        }
        WriteByte(pAck, Asserted(g_pAssociationReputationMgr)->GetHaroerisWinner());
        WriteTempleTime(pAck, dtOpen);
        WriteTempleTime(pAck, dtClose);
        WriteTempleCounts(pAck, "TEMPLE_HAROERIS");
    }
    else
    {
        WriteByte(pAck, 1);
    }
    SendAndRelease(pMsg->m_dwSessionID, pAck);
    // The message loop releases the request (the original released it here too).
}

// 0x7CE6 {BYTE action, ...}: the temple worlds of a game server. 1 opens the Seth temple
// (0xBCE6 {2, the two WORDs, world, layer}), 3 sets the close time of a layer, 4 checks the
// capacity of a layer for a user (0xBCE6 {5, result, JID, rest}), 6 reserves the enter.
void CMainProcess::OnMsg_7CE6(CMsg* pMsg, DWORD, DWORD_PTR, CMassiveMsg*)
{
    BYTE byAction = 0;
    pMsg->Read(byAction);
    CMsg* pAck = AllocMsg(0xBCE6);
    switch (byAction)
    {
    case 1:
        {
            WORD w1 = 1;
            WORD w2 = 1;
            WORD wWorldID = 1;
            WORD wLayerID = 1;
            pMsg->Read(w1);
            pMsg->Read(w2);
            if (TempleSeth_OpenGameWorld(&wWorldID, &wLayerID) == 1)
            {
                WriteByte(pAck, 2);
                pAck->WriteBytes(&w1, 2);
                pAck->WriteBytes(&w2, 2);
                pAck->WriteBytes(&wWorldID, 2);
                pAck->WriteBytes(&wLayerID, 2);
            }
            g_pBSNet->SendMsg(pMsg->m_dwSessionID, pAck);
            break;
        }
    case 3:
        {
            WORD wWorldID = 1;
            WORD wLayerID = 1;
            WORD wSeconds = 0;
            pMsg->Read(wWorldID);
            pMsg->Read(wLayerID);
            pMsg->Read(wSeconds);
            DWORD dwRemain = 1000 * wSeconds;
            CGameWorld* pWorld = Asserted(g_pGameWorldMgr)->FindWorld(wWorldID);
            if (!pWorld)
            {
                BSAssertFail();
                break;
            }
            pWorld->SetLayerCloseTime(wLayerID, dwRemain);
            break;
        }
    case 4:
        {
            DWORD dwWorldLayer = MAKELONG(1, 1);
            DWORD dwJID = 0;
            pMsg->Read(dwWorldLayer);
            pMsg->Read(dwJID);
            CGameWorld* pWorld = Asserted(g_pGameWorldMgr)->FindWorld(LOWORD(dwWorldLayer));
            if (!pWorld)
            {
                BSAssertFail();
                break;
            }
            CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
            BYTE byResult = pWorld->CheckLayerCapacity(HIWORD(dwWorldLayer), pUser);
            WriteByte(pAck, 5);
            WriteByte(pAck, byResult);
            pAck->WriteBytes(&dwJID, 4);
            pAck->CopyPayloadFrom(pMsg, 1);
            g_pBSNet->SendMsg(pMsg->m_dwSessionID, pAck);
            break;
        }
    case 6:
        {
            DWORD dwWorldLayer = MAKELONG(1, 1);
            DWORD dwJID = 0;
            pMsg->Read(dwWorldLayer);
            pMsg->Read(dwJID);
            CUser* pUser = GetSingleton_CClientManager()->FindUserByJID(dwJID);
            Asserted(g_pGameWorldMgr)->ReserveEnter(reinterpret_cast<const WORD*>(&dwWorldLayer), pUser);
            break;
        }
    default:
        break;
    }
    g_pBSNet->ReleaseMsg(pAck);
    // The message loop releases the request (the original released it here too).
}
