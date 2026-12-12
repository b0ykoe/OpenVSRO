#include "SR_GameServer/Transaction.h"

#include "BSNet/IBSNet.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/AsyncQuery_ItemXChanger.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Guild.h"
#include "SR_GameServer/OverlappedJobMgr.h"
#include "SR_GameServer/TradeMgr.h"

#include "BSLib/Util/DateTimeUtil.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataMisc.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery_OpenMarket.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/AsyncQuery_TimedJob.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/MainProcess.h"
#include <strsafe.h>
#include "SR_GameServer/Party.h"
#include "SR_GameServer/TrainingCamp.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/MessengerMgr.h"        // CMessengerMgr::OnTrsFailed
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/Region.h"                 // CRegion::m_pRef

namespace
{

// The vf08 of the jobs: the class name and the query type.
void DumpQueryType(const char* pszFormat, BYTE byQueryType)
{
    LogPrintf(0x2000000, pszFormat, byQueryType);
}

// The head of a request to the shard manager: the opcode, the query type and the owner ID.
CMsg* NewShardRequest(const trs_wait_response* pJob, WORD wOpcode)
{
    CMsg* pMsg = g_pBSNet->AllocMsg(FALSE);
    pMsg->SetOpcode(wOpcode);
    pMsg->WriteBytes(&pJob->m_byQueryType, 1);
    pMsg->WriteBytes(&pJob->m_dwOwnerID, 4);
    return pMsg;
}

void WriteDWORD(CMsg* pMsg, const DWORD& dwValue)
{
    pMsg->WriteBytes(&dwValue, 4);
}

void WriteBYTE(CMsg* pMsg, DWORD dwValue)
{
    BYTE byValue = (BYTE)dwValue;
    pMsg->WriteBytes(&byValue, 1);
}

// The player of the JID when it is still a player with that JID.
CGObjPC* FindLockablePC(DWORD dwJID)
{
    CGObjPC* pPC = CGame::FindPCByJID(dwJID);
    if (!pPC || !GObj_Cast((CGObjChar*)pPC)->IsPC() || GObj_Cast(pPC)->GetJID() != dwJID)
        return NULL;
    return pPC;
}

// The checked lock / unlock of the jobs: slot 342 of the player of the JID.
void SetPCLock(DWORD dwJID, BYTE byLock)
{
    CGObjPC* pPC = FindLockablePC(dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(byLock);
}

// The lock of the party job: the player is asserted, then called.
void SetPCLockAsserted(CGObjPC* pPC, BYTE byLock)
{
    if (!pPC)
        BSAssertFail();
    ((CGObjChar*)pPC)->SetAsyncQueryPending(byLock);
}

// The counted unlock of the guild and training camp jobs (the requester): unlocked while the
// lock count of the player is positive, logged otherwise.
void UnlockCounted(const trs_wait_response* pJob, DWORD dwJID, const char* pszFormat)
{
    CGObjPC* pPC = FindLockablePC(dwJID);
    if (!pPC)
        return;
    if (pPC->m_nLockCount > 0)
    {
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
        return;
    }
    BOOL bRegistered =
        GetSingleton_COverlappedJobMgr()->Find(pJob->m_dwOwnerID, 0) != NULL;
    // The query type first, then the lock count (the binary swaps them).
    LogPrintf(0x2000000, pszFormat, pJob->m_byQueryType, pPC->m_nLockCount,
              bRegistered);
}

// ---------------------------------------------------------------------------------------------
// Char log details: the text (+34) and the position of the player (+18) by operation. Without
// a text of its own the record takes the description. +10 / +14 are object IDs, pointers or
// values depending on the operation.


// The job, murder state and free battle team names of a character, as the kill logs print
// them.
struct LOG_CHAR_TEXTS
{
    std::string strJob;
    std::string strMurder;
    std::string strTeam;

    void Fill(CGObjChar* pChar)
    {
        CLogBuilder::GetJobName(pChar, &strJob);
        CLogBuilder::GetMurderStateName(pChar->GetMurderState(), &strMurder);
        CLogBuilder::GetFreeBattleTeamName((CGObjPC*)pChar, &strTeam);
    }
};

// The "[My: ...] [His(name): ...]" text of a fight between two players.
HRESULT FormatPlayerVsPlayer(char* pszText, CGObjChar* pMine, CGObjChar* pHis)
{
    LOG_CHAR_TEXTS mine;
    LOG_CHAR_TEXTS his;
    mine.Fill(pMine);
    his.Fill(pHis);
    return StringCchPrintfA(pszText, 0x400, "[My: %s, %s, %s] [His(%s): %s, %s, %s]",
                            mine.strJob.c_str(), mine.strMurder.c_str(), mine.strTeam.c_str(),
                            ((CGObj*)pHis)->GetName(), his.strJob.c_str(),
                            his.strMurder.c_str(), his.strTeam.c_str());
}

BOOL AssertFalse()
{
    BSAssertFail();
    return FALSE;
}

void SetLogSerial(_LogItem* pLog, __int64 nSerial)
{
    pLog->m_dwSerialLow = (DWORD)nSerial;
    pLog->m_dwSerialHigh = (DWORD)(nSerial >> 32);
}

// +20 / +24 take the 64-bit value +68.
void CopyValueToGold(_LogItem* pLog)
{
    pLog->m_dwGoldLow = (DWORD)pLog->m_n68;
    pLog->m_dwGoldHigh = (DWORD)(pLog->m_n68 >> 32);
}

DWORD MakeLong(WORD wHigh, WORD wLow)
{
    return ((DWORD)wHigh << 16) | wLow;
}

__int64 GetRemainGold(CGObjChar* pChar)
{
    return ((CGObjPC*)pChar)->GetRecord()->RemainGold;
}

// The token kinds 6 .. 10: the remaining count of a token exchange (operation 41) and the sum
// of the tokens of a player (operation 32).
const char* const s_apszRemainTokenFormat[5] =
{
    "Remain TokenBrass : %d ==> %d",
    "Remain TokenSteel : %d ==> %d",
    "Remain TokenSilver : %d ==> %d",
    "Remain TokenGold : %d ==> %d",
    "Remain TokenMedal : %d ==> %d",
};

const char* const s_apszTokenSumFormat[5] =
{
    "Brass - %d, ",
    "Steel - %d, ",
    "Silver - %d, ",
    "Gold - %d",
    "Medal - %d",
};

// The seconds from now to the time value of a slot (the end time of operations 125 .. 127,
// 169 / 170).
LONG GetSecondsUntil(DWORD dwTime)
{
    CDateTime dtNow = CDateTime::GetCurrent();
    CDateTime dtEnd;
    dtEnd.m_time = (__time32_t)dwTime;
    return (dtEnd - dtNow).GetTotalSeconds();
}

// +0C / +18 of most item operations: the reference ID and the Data column of the item.
void SetItemRefAndData(_LogItem* pLog, CGItem* pItem)
{
    pLog->m_dwRefItemID = GObj_Cast(pItem)->GetRefObjID();
    pLog->m_dwData = pItem->GetRecord()->Data;
}

// Operations 10 / 20 / 21 / 119 / 120 / 146 / 147: an equipment item gets its durability pair
// and text, others the Data column.
void SetEquipmentData(_LogItem* pLog, CGItem* pItem)
{
    DWORD dwData = pItem->GetRecord()->Data;
    if (GObj_Cast(pItem)->IsEquip())
    {
        pLog->m_dwData = MakeLong(pItem->GetMaxDurability(), (WORD)dwData);
        pLog->m_strDesc.clear();
        pItem->GetText(8, &pLog->m_strDesc);
        pLog->m_dwRefItemID = GObj_Cast(pItem)->GetRefObjID();
    }
    else
    {
        pLog->m_dwData = dwData;
        pLog->m_dwRefItemID = GObj_Cast(pItem)->GetRefObjID();
    }
}

// The items that are logged when dropped or picked up without being equipment (operations 30 /
// 31 / 114).
BOOL IsLoggedDropItem(CGItem* pItem)
{
    WORD wTypeID;
    return GObj_Cast(pItem)->IsQuest_n_EventItem() || GObj_Cast(pItem)->IsCashItem() ||
           InstanceItem_IsTypeID(*GObj_Cast(pItem)->GetTID(&wTypeID), 3, 11, 2) ||
           InstanceItem_IsTypeID(*GObj_Cast(pItem)->GetTID(&wTypeID), 3, 10) ||
           InstanceItem_IsTypeID(*GObj_Cast(pItem)->GetTID(&wTypeID), 3, 11, 1) ||
           RefTID_Is_3_3_11_7(*GObj_Cast(pItem)->GetTID(&wTypeID)) ||
           RefTID_Is_3_3_11_3(*GObj_Cast(pItem)->GetTID(&wTypeID)) ||
           InstanceItem_IsTypeID(*GObj_Cast(pItem)->GetTID(&wTypeID), 3, 5, 1) ||
           GObj_Cast(pItem)->IsSpecialty();
}

}  // namespace


// The object 0xCC4CAC.
CLogBuilder g_LogBuilder;

CLogBuilder::CLogBuilder()
{
}

CLogBuilder::~CLogBuilder()
{
}

// ---------------------------------------------------------------------------------------------
// Names

void CLogBuilder::GetJobName(CGObjChar* pChar, std::string* pstrName)
{
    switch (GObj_Cast(pChar)->GetJobState())
    {
    case 1:
        pstrName->assign("Trader", 6);
        break;
    case 2:
        pstrName->assign("Robber", 6);
        break;
    case 3:
        pstrName->assign("Hunter", 6);
        break;
    default:
        pstrName->assign("no job", 6);
        break;
    }
}

void CLogBuilder::GetMurderStateName(BYTE byState, std::string* pstrName)
{
    switch (byState)
    {
    case 0:
        pstrName->assign("Neutral", 7);
        break;
    case 1:
        pstrName->assign("Assaulter", 9);
        break;
    case 2:
        pstrName->assign("Murderer", 8);
        break;
    default:
        pstrName->assign("Unknown", 7);
        break;
    }
}

void CLogBuilder::GetFreeBattleTeamName(CGObjPC* pPC, std::string* pstrName)
{
    pstrName->assign("no freebattle team", 0x12);
    if (!pPC)
        return;
    switch (pPC->m_byFreeBattleTeam)
    {
    case 1:
        *pstrName = "JuJak";
        break;
    case 2:
        *pstrName = "HyeonMu";
        break;
    case 3:
        *pstrName = "CheongRyong";
        break;
    case 4:
        *pstrName = "BackHo";
        break;
    case 5:
        *pstrName = "Kirin";
        break;
    }
}

void CLogBuilder::FormatPosition(std::string* pstrPos, CGObj* pObj)
{
    const CRegion* pRegion = pObj->m_pRegion;
    if (!pRegion)
        return;
    const Vector3* pPos = pObj->GetPos();
    char szPos[0x200];
    if (StringCchPrintfA(szPos, sizeof(szPos), "%s(0x%x) (%d, %d)",
                         pRegion->m_pRef->AreaName.c_str(), pObj->m_WorldContext.m_wRegionID,
                         (int)pPos->x, (int)pPos->z) != S_OK)
        BSAssertFail();
    pstrPos->assign(szPos, strlen(szPos));
}

void CLogBuilder::GetStorageLogOperation(BYTE* pbyLogOp, BYTE* pby1C, BYTE byKind,
                                         BYTE byOperation)
{
    *pbyLogOp = 0xFF;
    *pby1C = 0xFF;
    switch (byOperation)
    {
    case 0:
    case 1:
    case 16:
        if (byOperation)
            *pby1C = (byOperation != 16) + 2;
        else
            *pby1C = 0;
        switch (byKind)
        {
        case 0: *pbyLogOp = 10; break;
        case 1: *pbyLogOp = 11; break;
        case 2: *pbyLogOp = 13; break;
        case 3: *pbyLogOp = 14; break;
        case 4: *pbyLogOp = 15; break;
        }
        break;
    case 2:
        *pbyLogOp = 20;
        *pby1C = 3;
        break;
    case 3:
        *pbyLogOp = 21;
        *pby1C = 0;
        break;
    case 4:
        *pbyLogOp = 54;
        break;
    case 5:
        *pbyLogOp = 55;
        break;
    case 6:
    case 17:
    case 28:
        if (byOperation == 6 || byOperation == 28)
        {
            *pby1C = 0;
            *pbyLogOp = byOperation == 6 ? 30 : 114;
        }
        else
        {
            *pby1C = 2;
            *pbyLogOp = 114;
        }
        break;
    case 7:
    case 18:
        *pby1C = byOperation == 7 ? 0 : 2;
        *pbyLogOp = 31;
        break;
    case 8:
    case 19:
    case 43:
        // 24 cannot reach this case (it has its own).
        if (byOperation == 8 || byOperation == 24 || byOperation == 43)
            *pby1C = 0;
        else
            *pby1C = 2;
        *pbyLogOp = 32;
        break;
    case 9:
    case 20:
        *pby1C = byOperation == 9 ? 0 : 2;
        *pbyLogOp = 33;
        break;
    case 10:
        *pbyLogOp = 34;
        break;
    case 11:
        *pbyLogOp = 23;
        break;
    case 12:
        *pbyLogOp = 22;
        break;
    case 13:
        *pbyLogOp = 56;
        break;
    case 14:
    case 21:
        *pby1C = byOperation == 14 ? 0 : 2;
        *pbyLogOp = 40;
        break;
    case 15:
    case 22:
        *pby1C = byOperation == 15 ? 0 : 2;
        *pbyLogOp = 41;
        break;
    case 24:
        *pby1C = 0;
        *pbyLogOp = 35;
        break;
    case 29:
        *pby1C = 4;
        switch (byKind)
        {
        case 0: *pbyLogOp = 10; break;
        case 1: *pbyLogOp = 11; break;
        case 3: *pbyLogOp = 14; break;
        }
        break;
    case 30:
        *pbyLogOp = 119;
        *pby1C = 4;
        break;
    case 31:
        *pbyLogOp = 120;
        *pby1C = 0;
        break;
    case 32:
        *pbyLogOp = 117;
        break;
    case 33:
        *pbyLogOp = 118;
        break;
    case 34:
        *pbyLogOp = 42;
        break;
    case 35:
        *pbyLogOp = 0x92;
        *pby1C = 0;
        break;
    case 36:
        *pbyLogOp = 0x93;
        *pby1C = 5;
        break;
    case 39:
        if (byKind <= 1)
        {
            *pbyLogOp = 0x9B;
            *pby1C = 6;
        }
        else
        {
            *pbyLogOp = 0x9A;
            *pby1C = 0;
        }
        break;
    case 40:
        if (byKind <= 2)
        {
            *pbyLogOp = 0x9C;
            *pby1C = 0;
        }
        else
        {
            *pbyLogOp = 0x9A;
            *pby1C = 0;
        }
        break;
    case 41:
        *pbyLogOp = 0x9E;
        *pby1C = 6;
        break;
    case 42:
        *pbyLogOp = 0x9D;
        *pby1C = 0;
        break;
    }
}

// ---------------------------------------------------------------------------------------------
// Posting

bool CLogBuilder::PostCharLog(_LogChar* pLog)
{
    AQ_LogWriter* pJob = AQ_LogWriter::Alloc();
    if (!pJob->InitChar(*pLog))
    {
        pJob->ReturnToPool();
        return false;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    CTask* pTask = pMain->m_apOverlapTask[2];
    if (!pTask)
    {
        pJob->ReturnToPool();
        return false;
    }
    return pMain->PostJobToTask(pJob, pTask);
}

bool CLogBuilder::PostItemLog(_LogItem* pLog)
{
    AQ_LogWriter* pJob = AQ_LogWriter::Alloc();
    if (!pJob->InitItem(*pLog))
    {
        pJob->ReturnToPool();
        return false;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    CTask* pTask = pMain->m_apOverlapTask[3];
    if (!pTask)
    {
        pJob->ReturnToPool();
        return false;
    }
    return pMain->PostJobToTask(pJob, pTask);
}

bool CLogBuilder::PostSiegeFortressLog(_LogSiegeFortress* pLog)
{
    AQ_LogWriter* pJob = AQ_LogWriter::Alloc();
    if (!pJob->InitSiegeFortress(*pLog))
    {
        pJob->ReturnToPool();
        return false;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    CTask* pTask = pMain->m_apOverlapTask[4];
    if (!pTask)
    {
        pJob->ReturnToPool();
        return false;
    }
    return pMain->PostJobToTask(pJob, pTask);
}

bool CLogBuilder::PostServerEventLog(_LogServerEvent* pLog)
{
    AQ_LogWriter* pJob = AQ_LogWriter::Alloc();
    if (!pJob->InitServerEvent(*pLog))
    {
        pJob->ReturnToPool();
        return false;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    CTask* pTask = pMain->m_apOverlapTask[5];
    if (!pTask)
    {
        pJob->ReturnToPool();
        return false;
    }
    return pMain->PostJobToTask(pJob, pTask);
}

// ---------------------------------------------------------------------------------------------
// Fortress, server event and schedule logs

void CLogBuilder::LogSiegeFortress(DWORD dwFortressID, const char* pszDesc, BYTE byOperation,
                                   DWORD dw10, DWORD dw14, DWORD dw18)
{
    if (!dwFortressID)
        return;
    _LogSiegeFortress log;
    log.m_byOperation = byOperation;
    log.m_dwFortressID = dwFortressID;
    log.m_dw10 = dw10;
    log.m_dw14 = dw14;
    log.m_dw18 = dw18;
    if (pszDesc)
        log.m_strDesc.assign(pszDesc, strlen(pszDesc));
    PostSiegeFortressLog(&log);
}

void CLogBuilder::LogServerEvent(DWORD dwEventID, const char* pszDesc)
{
    if (!dwEventID)
        return;
    _LogServerEvent log;
    log.m_dwEventID = dwEventID;
    log.m_byType = 4;
    if (pszDesc)
        log.m_strDesc.assign(pszDesc, strlen(pszDesc));
    PostServerEventLog(&log);
}

void CLogBuilder::LogSchedule(std::string str08, DWORD dw24, std::string str28, DWORD dw44,
                              std::string str48)
{
    AQ_LogWriter* pJob = AQ_LogWriter::Alloc();
    _LogSchedule log;
    log.m_strModule.assign(str08, 0, std::string::npos);
    log.m_dwServerID = dw24;
    log.m_strDefine.assign(str28, 0, std::string::npos);
    log.m_dwScheduleID = dw44;
    log.m_strState.assign(str48, 0, std::string::npos);
    if (!pJob->InitSchedule(log))
    {
        pJob->ReturnToPool();
        return;
    }
    CMainProcess* pMain = GetSingleton_CMainProcess();
    CTask* pTask = pMain->m_apOverlapTask[6];
    if (pTask)
        pMain->PostJobToTask(pJob, pTask);
    else
        pJob->ReturnToPool();
}

// ---------------------------------------------------------------------------------------------
// Char logs

void CLogBuilder::LogChar(const char* pszDesc, CGObjPC* pPC, BYTE byOperation, DWORD_PTR dw10,
                          DWORD_PTR dw14)
{
    if (!pPC)
        return;
    _LogChar log;
    log.m_dwCharID = pPC->GetCharID();
    log.m_byOperation = byOperation;
    log.m_dwData1 = dw10;
    log.m_dwData2 = dw14;
    FillCharLog(&log, pszDesc, pPC);
    PostCharLog(&log);
}

void CLogBuilder::LogCharByID(const char* pszDesc, DWORD_PTR dwCharID, BYTE byOperation,
                              DWORD_PTR dw10,
                              DWORD_PTR dw14)
{
    if (!dwCharID)
        return;
    _LogChar log;
    log.m_byOperation = byOperation;
    log.m_dwData1 = dw10;
    log.m_dwCharID = (DWORD)dwCharID;
    log.m_dwData2 = dw14;
    FillCharLog(&log, pszDesc, NULL);
    PostCharLog(&log);
}

void CLogBuilder::FillCharLog(_LogChar* pLog, const char* pszDesc, CGObjPC* pPC)
{
    CGObjChar* pChar = (CGObjChar*)pPC;
    char szText[0x400];
    szText[0] = 0;
    switch (pLog->m_byOperation)
    {
    case 9:
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d",
                             pPC->GetRecord()->RemainGold) != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szText;
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        break;
    case 11:
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d",
                             pPC->GetRecord()->RemainGold) != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szText;
        break;
    case 19:
    {
        // +10 is the other player itself.
        CGObjChar* pOther = (CGObjChar*)pLog->m_dwData1;
        if (!pOther || !GObj_Cast(pOther)->IsPC())
        {
            BSAssertFail();
            return;
        }
        if (pLog->m_dwData2 == 5)
        {
            std::string strMyGuild("unknown guild");
            std::string strHisGuild("unknown guild");
            GObj_Cast(pChar)->GetGuildName(&strMyGuild);
            GObj_Cast(pOther)->GetGuildName(&strHisGuild);
            if (StringCchPrintfA(szText, sizeof(szText), "[%s vs %s(victim: %s)]",
                                 strMyGuild.c_str(), strHisGuild.c_str(),
                                 ((CGObj*)pOther)->GetName()) != S_OK)
                BSAssertFail();
        }
        else
        {
            if (FormatPlayerVsPlayer(szText, pChar, pOther) != S_OK)
                BSAssertFail();
        }
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        pLog->m_strDesc = szText;
        break;
    }
    case 20:
    case 101:
    {
        CGObjChar* pObj = CGame::FindObjectByID((DWORD)pLog->m_dwData1);
        if (!pObj || !GObj_Cast((CGObj*)pObj)->IsChar())
        {
            pLog->m_strDesc = "By Unknown Object";
        }
        else if (GObj_Cast(pObj)->IsPC())
        {
            if (FormatPlayerVsPlayer(szText, pChar, pObj) != S_OK)
                BSAssertFail();
            pLog->m_strDesc = szText;
        }
        else if (GObj_Cast((CGObj*)pObj)->IsMercenary() != 1)
        {
            LOG_CHAR_TEXTS mine;
            mine.Fill(pChar);
            if (StringCchPrintfA(szText, sizeof(szText), "[My: %s, %s, %s] vs [Monster: %s]",
                                 mine.strJob.c_str(), mine.strMurder.c_str(),
                                 mine.strTeam.c_str(), ((CGObj*)pObj)->GetName()) != S_OK)
                BSAssertFail();
            pLog->m_strDesc = szText;
        }
        else
        {
            std::string strName("Unknown");
            std::string strGuild("Unknown");
            CGObjChar* pOwner = static_cast<CGObjCOS*>(pObj)->GetOwner();
            if (pOwner)
            {
                strName = ((CGObj*)pOwner)->GetName();
                GObj_Cast(pOwner)->GetGuildName(&strGuild);
            }
            // Asserts when the text was not written (the binary asserts on S_OK).
            if (StringCchPrintfA(szText, sizeof(szText), "[His(%s) guild:[%s]", strName.c_str(),
                                 strGuild.c_str()) != S_OK)
                BSAssertFail();
            pLog->m_strDesc = szText;
        }
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        break;
    }
    case 21:
        if (pLog->m_dwData1 == 3 && pLog->m_dwData2)
        {
            pLog->m_strDesc = "Unknown(^^;)";
            CGObjChar* pObj = CGame::FindObjectByID((DWORD)pLog->m_dwData2);
            if (pObj)
                pLog->m_strDesc = ((CGObj*)pObj)->GetName();
        }
        break;
    case 60:
    case 103:
    case 61:
    case 104:
        if (pszDesc && lstrlenA(pszDesc) > 0)
            pLog->m_strDesc = pszDesc;
        else
            BSAssertFail();
        break;
    case 67:
    case 107:
        if (pszDesc && lstrlenA(pszDesc) > 0)
        {
            pLog->m_strDesc = pszDesc;
        }
        else
        {
            pLog->m_strDesc = "unknown";
            BSAssertFail();
        }
        break;
    case 73:
    {
        std::string strGuild;
        GObj_Cast(pChar)->GetGuildName(&strGuild);
        if (StringCchPrintfA(szText, sizeof(szText), "Invested %d SP to guild [%s]",
                             pLog->m_dwData1, strGuild.c_str()) != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szText;
        break;
    }
    case 75:
    {
        const CInstanceGuildWar* pWar = (const CInstanceGuildWar*)pLog->m_dwData1;
        if (!pWar)
        {
            BSAssertFail();
            return;
        }
        if (StringCchPrintfA(szText, sizeof(szText),
                             "GuildWar Guild[%d,%d] Due[%d-%d-%d %d:%d:%d] Lodged[%d] VPoint[%d]",
                             pWar->Guild[0], pWar->Guild[1], (int)pWar->WarEndTime.year,
                             pWar->WarEndTime.month, pWar->WarEndTime.day,
                             pWar->WarEndTime.hour, pWar->WarEndTime.minute,
                             pWar->WarEndTime.second, pWar->LodgedGold,
                             g_adwGuildWarVictoryPoint[pWar->VictoryPointIndex]) != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szText;
        break;
    }
    case 76:
    {
        const CInstanceGuildWar* pWar = (const CInstanceGuildWar*)pLog->m_dwData1;
        if (!pWar)
        {
            BSAssertFail();
            return;
        }
        if (StringCchPrintfA(szText, sizeof(szText), "GuildWar Guild[%d,%d] Surrendered Guild[%d]",
                             pWar->Guild[0], pWar->Guild[1], pLog->m_dwData2) != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szText;
        break;
    }
    case 77:
    {
        // +14 is the name of the winner.
        const CInstanceGuildWar* pWar = (const CInstanceGuildWar*)pLog->m_dwData1;
        if (!pWar)
        {
            BSAssertFail();
            return;
        }
        HRESULT hr;
        if (pLog->m_dwData2)
        {
            hr = StringCchPrintfA(szText, sizeof(szText), "GuildWar Guild[%d,%d] Winner[%s]",
                                  pWar->Guild[0], pWar->Guild[1], (const char*)pLog->m_dwData2);
        }
        else
        {
            BSAssertFail();
            hr = StringCchPrintfA(szText, sizeof(szText), "GuildWar Guild[%d,%d] Winner[Unknown]",
                                  pWar->Guild[0], pWar->Guild[1]);
        }
        if (hr != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szText;
        break;
    }
    case 80:
        pLog->m_strDesc = pszDesc;
        break;
    case 82:
        StringCchPrintfA(szText, sizeof(szText), "Mercenary Count[%d]", pLog->m_dwData2);
        pLog->m_strDesc = szText;
        break;
    case 85:
        pLog->m_strDesc = pszDesc;
        break;
    case 93:
    case 94:
    case 95:
        if (!pszDesc)
            BSAssertFail();
        pLog->m_strDesc = pszDesc;
        break;
    case 96:
        if (StringCchPrintfA(szText, sizeof(szText), "Trijob Reward Received: %u gold",
                             pLog->m_dwData1) != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szText;
        break;
    case 97:
        if (StringCchPrintfA(szText, sizeof(szText),
                             "Trader Contributed to hunter guild: %u gold", pLog->m_dwData1) != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szText;
        break;
    case 100:
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        break;
    case 106:
    {
        char szCamp[0x400];
        memset(szCamp, 0, sizeof(szCamp));
        if (StringCchPrintfA(szCamp, sizeof(szCamp), "CampID : %d", pLog->m_dwData1) != S_OK)
            BSAssertFail();
        pLog->m_strDesc = szCamp;
        break;
    }
    case 210:
    case 214:
    case 216:
    case 217:
    case 218:
    case 219:
        // The (empty) text buffer; the description follows below.
        if (pszDesc && lstrlenA(pszDesc) > 0)
            pLog->m_strDesc = szText;
        break;
    case 211:
    case 212:
        if (pszDesc && lstrlenA(pszDesc))
            StringCchPrintfA(szText, sizeof(szText), "%s,%d", pszDesc, pLog->m_dwData1);
        else
            StringCchPrintfA(szText, sizeof(szText), "##Nonamed##,%d", pLog->m_dwData1);
        pLog->m_strDesc = szText;
        break;
    case 215:
    {
        // A pet (+14, the object) was killed by the object +10; both values are cleared.
        CGObjChar* pPet = (CGObjChar*)pLog->m_dwData2;
        CGObjChar* pKiller = CGame::FindObjectByID((DWORD)pLog->m_dwData1);
        pLog->m_dwData2 = 0;
        pLog->m_dwData1 = 0;
        if (!pPet || GObj_Cast(pPet)->IsSilkPet() == 1)
            return;
        if (!GObj_Cast(pPet)->IsGoldPet())
        {
            LogPrintf(0x2000000, "who are you ? -_-+");
            return;
        }
        if (!CGObjCOS::GetHGP((CGObj*)pPet))
        {
            StringCchPrintfA(szText, sizeof(szText), "Starvation");
        }
        else if (!pKiller || !GObj_Cast((CGObj*)pKiller)->IsChar())
        {
            StringCchPrintfA(szText, sizeof(szText), "By Unknown Obj[HP: %d, HGP: %d]",
                             pPet->GetHP(), (int)CGObjCOS::GetHGP((CGObj*)pPet));
        }
        else
        {
            LOG_CHAR_TEXTS mine;
            LOG_CHAR_TEXTS his;
            if (GObj_Cast(pKiller)->IsPC())
            {
                mine.Fill(pChar);
                his.Fill(pKiller);
                StringCchPrintfA(szText, sizeof(szText), "%s,%s,%s,%s vs %s(PC),%s,%s,%s",
                                 mine.strJob.c_str(), mine.strMurder.c_str(),
                                 mine.strTeam.c_str(), ((CGObj*)pPet)->GetName(),
                                 ((CGObj*)pKiller)->GetName(), his.strJob.c_str(),
                                 his.strMurder.c_str(), his.strTeam.c_str());
            }
            else if (GObj_Cast((CGObj*)pKiller)->IsPet())
            {
                // A pet of another player: its owner's names.
                CGObjChar* pOwner = static_cast<CGObjCOS*>(pKiller)->GetOwner();
                if (pOwner)
                {
                    mine.Fill(pChar);
                    his.Fill(pOwner);
                    StringCchPrintfA(szText, sizeof(szText), "%s,%s,%s,%s vs %s(PET),%s,%s,%s",
                                     mine.strJob.c_str(), mine.strMurder.c_str(),
                                     mine.strTeam.c_str(), ((CGObj*)pPet)->GetName(),
                                     ((CGObj*)pKiller)->GetName(), his.strJob.c_str(),
                                     his.strMurder.c_str(), his.strTeam.c_str());
                }
            }
            else if (pKiller->IsMob())
            {
                mine.Fill(pChar);
                StringCchPrintfA(szText, sizeof(szText), "%s,%s,%s vs %s", mine.strJob.c_str(),
                                 mine.strMurder.c_str(), mine.strTeam.c_str(),
                                 ((CGObj*)pKiller)->GetName());
            }
            else
            {
                StringCchPrintfA(szText, sizeof(szText), "By Unknown Obj[RefID: %d]",
                                 GObj_Cast((CGObj*)pKiller)->GetRefObjID());
            }
        }
        pLog->m_strDesc = szText;
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        break;
    }
    case 235:
    case 236:
    {
        // +10 is the fortress ID; the description is the item name.
        RefSiegeFortress* pFortress = GetSingleton_CGameReferenceData()->FindSiegeFortress((int)pLog->m_dwData1);
        if (!pFortress)
        {
            BSAssertFail();
            if (pLog->m_byOperation == 235)
                LogPrintf(0x2000001, "[LOG_CHAREVENT_SIEGE_FORTRESS_REWARD_ADD_SUCCESS_ITEM] Not "
                          "found SiegeFortress information!!. FortressID : %d", pLog->m_dwData1);
            else
                LogPrintf(0x2000001, "[LOG_CHAREVENT_SIEGE_FORTRESS_REWARD_ADD_FAILED_ITEM] Not "
                          "found SiegeFortress information!!. FortressID : %d", pLog->m_dwData1);
            break;
        }
        if (StringCchPrintfA(szText, sizeof(szText), "FortressName : %s, ItemName : %s",
                             pFortress->CodeName128.c_str(), pszDesc) != S_OK)
            BSAssertFail();
        else
            pLog->m_strDesc = szText;
        break;
    }
    case 237:
        pLog->m_strDesc = szText;
        break;
    case 243:
        if (pszDesc && lstrlenA(pszDesc) > 0)
            pLog->m_strDesc = pszDesc;
        else
            BSAssertFail();
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        break;
    }
    if (!pLog->m_strDesc.size() && pszDesc && lstrlenA(pszDesc) > 0)
        pLog->m_strDesc = pszDesc;
}

RefSiegeFortress* CReferenceData::FindSiegeFortress(int nFortressID)
{
    const CReferenceData::RefSiegeFortressVector& vec =
        m_vecSiegeFortress;
    for (CReferenceData::RefSiegeFortressVector::const_iterator it = vec.begin();
         it != vec.end(); ++it)
    {
        if ((*it)->FortressID == nFortressID)
            return *it;
    }
    return NULL;
}

// ---------------------------------------------------------------------------------------------
// Item logs: an exception of the detail builder still writes the record with the text
// "could not write by exception" (+44).

void CLogBuilder::LogItem(CGObjChar* pChar, CGObjChar* pOther, BYTE byOperation, BYTE byFrom,
                          BYTE byTo, DWORD dw64, __int64 n68, CGItem* pItem, const void* pParam,
                          __int64 n70)
{
    if (!pChar || !GObj_Cast(pChar)->IsPC())
        return;
    _LogItem log;
    log.m_abyStorageOpFromTo[1] = byOperation;
    log.m_abyStorageOpFromTo[0] = 0xFF;
    log.m_dwCharID = ((CGObjPC*)pChar)->GetCharID();
    log.m_abyStorageOpFromTo[2] = byFrom;
    log.m_abyStorageOpFromTo[3] = byTo;
    log.m_dw64 = dw64;
    log.m_n68 = n68;
    log.m_dwSerialLow = 0;
    log.m_dwSerialHigh = 0;
    log.m_n70 = n70;
    BOOL bFilled;
    try
    {
        bFilled = FillItemLog(pItem, pParam, &log, pChar, (CGObj*)pChar, pOther, 0);
    }
    catch (...)
    {
        log.m_strDesc = "could not write by exception";
        bFilled = TRUE;
    }
    if (bFilled)
        PostItemLog(&log);
}

void CLogBuilder::LogStorageUpdate(STORAGE_UPDATE* pUpdate)
{
    CGObjPC* pPC = pUpdate->m_pPC;
    CGObjPC* pPC2 = pUpdate->m_pPC2;
    CGObjChar* pOwner = NULL;
    if (pUpdate->m_dwOwnerID)
        pOwner = CGame::FindObjectByID(pUpdate->m_dwOwnerID);
    if (!pPC || !pPC2)
        return;
    BYTE byLogOp;
    BYTE by1C;
    GetStorageLogOperation(&byLogOp, &by1C, pUpdate->m_byMoveType, pUpdate->m_byOperation);
    _LogItem log;
    log.m_abyStorageOpFromTo[1] = byLogOp;
    log.m_abyStorageOpFromTo[0] = by1C;
    log.m_dwCharID = pPC->GetCharID();
    log.m_abyStorageOpFromTo[2] = pUpdate->m_bySrcSlot;
    log.m_abyStorageOpFromTo[3] = pUpdate->m_bySlot;
    log.m_dw64 = (int)(short)pUpdate->m_wCount;
    log.m_n68 = pUpdate->m_List.anValue[0];
    log.m_n70 = *(const __int64*)&pUpdate->m_adwParam[4];
    log.m_dwData = (DWORD_PTR)pUpdate;
    log.m_dw78 = pUpdate->m_by08;
    log.m_dwSerialLow = (DWORD)pUpdate->m_nItemSerial;
    log.m_dwSerialHigh = (DWORD)(pUpdate->m_nItemSerial >> 32);
    if (pOwner)
        log.m_dwOwnerCharID = ((CGObjPC*)pOwner)->GetCharID();
    BOOL bFilled;
    try
    {
        bFilled = FillItemLog((CGItem*)pUpdate->m_adwParam[1], (const void*)pUpdate->m_adwParam[2],
                              &log, (CGObjChar*)pPC, (CGObj*)pPC2, NULL,
                                  (DWORD)pUpdate->m_adwParam[3]);
    }
    catch (...)
    {
        log.m_strDesc = "could not write by exception";
        bFilled = TRUE;
    }
    if (bFilled)
        PostItemLog(&log);
}

void CLogBuilder::LogOpenMarketGoods(BYTE byOperation, CGObjPC* pPC, openmarket_goods* pGoods)
{
    if (!pPC || !GObj_Cast((CGObjChar*)pPC)->IsPC())
        return;
    _LogItem log;
    log.m_abyStorageOpFromTo[1] = byOperation;
    log.m_abyStorageOpFromTo[0] = 0xFF;
    log.m_dwRefItemID = pGoods->RefItemID;
    log.m_dwData = pGoods->PersnalID;
    log.m_dw64 = pGoods->SellCnt;
    log.m_dwGoldLow = (DWORD)pGoods->Price;
    log.m_dwGoldHigh = (DWORD)(pGoods->Price >> 32);
    log.m_dwSerialLow = (DWORD)pGoods->Serial64;
    log.m_dwSerialHigh = (DWORD)(pGoods->Serial64 >> 32);
    log.m_n70 = pGoods->Deposit;
    DWORD dwCharID;
    switch (byOperation)
    {
    case 0xA3:
        dwCharID = pPC->GetCharID();
        log.m_abyStorageOpFromTo[2] = pGoods->m_bySlot;
        break;
    case 0xA4:
    case 0xA6:
    case 0xA7:
        dwCharID = pPC->GetCharID();
        log.m_abyStorageOpFromTo[3] = pGoods->m_bySlot;
        break;
    case 0xA5:
        log.m_abyStorageOpFromTo[3] = pGoods->m_bySlot;
        dwCharID = pGoods->m_dwSellerCharID;
        break;
    default:
        dwCharID = pPC->GetCharID();
        break;
    }
    log.m_dwCharID = (DWORD)dwCharID;
    BOOL bFilled;
    try
    {
        bFilled = FillOpenMarketLog(&log, pGoods, pPC);
    }
    catch (...)
    {
        log.m_strDesc = "could not write by exception";
        bFilled = TRUE;
    }
    if (bFilled)
        PostItemLog(&log);
}

// ---------------------------------------------------------------------------------------------
// Item log details: the reference ID (+0C), the serial (+10 / +14), the values +18 / +20 and the
// text (+44) of the operation, the position of the player (+28) for some, then the rent info of
// the logged item. A failed text asserts and returns FALSE (no log) unless noted.

BOOL CGStorage::IsValid()
{
    return (DWORD_PTR)m_pOwner != 0 && m_nType != -1;
}

void CLogBuilder::FillItemSerial(_LogItem* pLog, CGItem* pItem, CGItem* pFrom, CGItem* pTo,
                                 CGItem* pParam)
{
    if (!pLog)
        return;
    switch (pLog->m_abyStorageOpFromTo[1])
    {
    case 31: case 57: case 58: case 75: case 77: case 115: case 116: case 141: case 143:
    case 154: case 155: case 156:
        if (pItem)
            SetLogSerial(pLog, pItem->GetSerial());
        break;
    case 15: case 16: case 33: case 54: case 55: case 72: case 90: case 91: case 110: case 121:
    case 130: case 131: case 132: case 133: case 134: case 135: case 137: case 148:
        if (pFrom)
            SetLogSerial(pLog, pFrom->GetSerial());
        break;
    case 32:
    case 35:
        if (pTo)
            SetLogSerial(pLog, pTo->GetSerial());
        else
            BSAssertFail();
        break;
    case 122:
    case 123:
        // BUG(GS-382): the original stores edx:eax of the BOOL slot 37; the high DWORD is
        // register garbage there and 0 here.
        if (pParam)
            SetLogSerial(pLog, GObj_Cast(pParam)->IsTeleportGate());
        break;
    case 100: case 101: case 102: case 103: case 104: case 111:
        // BUG(GS-382): as above.
        if (pItem)
            SetLogSerial(pLog, GObj_Cast(pItem)->IsTeleportGate());
        break;
    case 151:
    case 152:
        // The item is an AQ_AvatarSpecial job here.
        if (pItem)
        {
            __int64 nSerial = ((AQ_AvatarSpecial*)pItem)->GetItemSerial();
            SetLogSerial(pLog, nSerial);
            if (!nSerial)
                BSAssertFail();
        }
        break;
    case 153:
    case 170:
        if (pItem)
        {
            __int64 nSerial = pItem->GetSerial();
            SetLogSerial(pLog, nSerial);
            if (!nSerial)
                BSAssertFail();
        }
        break;
    case 159:
        if (pFrom)
            SetLogSerial(pLog, pFrom->GetSerial());
        if (pTo)
            SetLogSerial(pLog, pTo->GetSerial());
        break;
    case 20: case 21: case 73: case 119: case 120: case 146: case 147: case 157: case 160:
        if (pTo)
            SetLogSerial(pLog, pTo->GetSerial());
        break;
    default:
        pLog->m_dwSerialLow = 0;
        pLog->m_dwSerialHigh = 0;
        break;
    }
}

BOOL CLogBuilder::AppendRentInfo(CGItem* pFrom, CGItem* pItem, std::string* pstrText,
                                 BYTE byOperation, CGItem* pTo)
{
    CGItem* pRentItem;
    switch (byOperation)
    {
    case 13: case 20: case 21: case 30: case 32: case 35: case 40: case 54: case 58: case 114:
    case 119: case 120:
        pRentItem = pTo;
        break;
    case 72:
    case 77:
        pRentItem = pFrom;
        break;
    case 31:
    case 57:
        pRentItem = pItem;
        break;
    default:
        return TRUE;
    }
    if (!pRentItem)
        return TRUE;
    int nRentType = pRentItem->GetRecord()->GetRentType();
    CInstanceItem* pRecord = pRentItem->GetRecord();
    if (!nRentType)
        return TRUE;

    char szText[0x80];
    memset(szText, 0, sizeof(szText));
    WORD wCanRecharge = pRecord->GetRentCanRecharge();
    WORD wCanDelete = pRecord->GetRentCanDelete();
    if (StringCchPrintfA(szText, sizeof(szText), "@%d%d", wCanDelete, wCanRecharge) != S_OK)
        return AssertFalse();
    *pstrText += szText;

    char szDate[0x80];
    if (nRentType & 1)
    {
        memset(szDate, 0, sizeof(szDate));
        TIMESTAMP_STRUCT tsBegin;
        TIMESTAMP_STRUCT tsEnd;
        pRecord->GetRentPeriod(&tsBegin, &tsEnd);
        if (StringCchPrintfA(szDate, sizeof(szDate), "@R%02d%02d%02d%02d%02d%02d%02d%02d%02d%02d",
                             tsBegin.year - 2000, tsBegin.month, tsBegin.day, tsBegin.hour,
                             tsBegin.minute, tsEnd.year - 2000, tsEnd.month, tsEnd.day,
                             tsEnd.hour, tsEnd.minute) != S_OK)
            return AssertFalse();
        *pstrText += szDate;
    }
    if (nRentType & 2)
    {
        memset(szDate, 0, sizeof(szDate));
        TIMESTAMP_STRUCT ts;
        pRecord->GetRentMeterRateTime(&ts);
        if (StringCchPrintfA(szDate, sizeof(szDate), "@N%02d%02d%02d%02d%02d", ts.year - 2000,
                             ts.month, ts.day, ts.hour, ts.minute) != S_OK)
            return AssertFalse();
        *pstrText += szDate;
    }
    *pstrText += "@";
    return TRUE;
}

BOOL CLogBuilder::FillItemLog(CGItem* pItem, const void* pParam, _LogItem* pLog,
                              CGObjChar* pChar, CGObj* pObj, CGObjChar* pOther, DWORD dwValue)
{
    if (!pChar || !GObj_Cast(pChar)->IsPC() || !pObj || !GObj_Cast(pObj)->IsChar())
        return FALSE;

    // The storage the from / to slots belong to.
    CGStorage* pStorage;
    BYTE byStorage = pLog->m_abyStorageOpFromTo[0];
    switch (byStorage)
    {
    case 3:
    case 4:
    case 5:
        if (!GObj_Cast(pObj)->IsPC())
            return AssertFalse();
        pStorage = static_cast<CGObjPC*>(pChar)->GetStorage(
            byStorage == 3 ? GOBJ_STORAGE_CHEST
                           : byStorage == 4 ? GOBJ_STORAGE_GUILD_CHEST : GOBJ_STORAGE_AVATAR);
        if (!pStorage->IsValid())
            return AssertFalse();
        break;
    default:
        pStorage = &((CGObjChar*)pObj)->m_Inventory;
        break;
    }

    char szText[0x400];
    szText[0] = 0;
    std::string strText;
    CGItem* pFrom = pStorage->GetItem(pLog->m_abyStorageOpFromTo[2]);
    CGItem* pTo = pStorage->GetItem(pLog->m_abyStorageOpFromTo[3]);
    CGItem* pParamItem = (CGItem*)pParam;
    if (!pLog->m_dwSerialLow && !pLog->m_dwSerialHigh)
        FillItemSerial(pLog, pItem, pFrom, pTo, pParamItem);

    BYTE byOperation = pLog->m_abyStorageOpFromTo[1];
    switch (byOperation)
    {
    case 10:
        if (pLog->m_abyStorageOpFromTo[0] == 0 && pLog->m_abyStorageOpFromTo[2] >= 13 && pLog->m_abyStorageOpFromTo[3] >= 13)
            return FALSE;
        // fall through
    case 20: case 21: case 119: case 120: case 146: case 147:
        if (!pTo)
            return AssertFalse();
        SetEquipmentData(pLog, pTo);
        break;

    case 11:
    {
        __int64 nFromSerial = 0;
        __int64 nToSerial = 0;
        if (!pTo)
            return AssertFalse();
        if (!pFrom)
        {
            pLog->m_dwData = MakeLong((WORD)pTo->GetStockCount(), 0);
        }
        else
        {
            WORD wTo = (WORD)pTo->GetStockCount();
            WORD wFrom = (WORD)pFrom->GetStockCount();
            pLog->m_dwData = MakeLong(wTo, wFrom);
            nFromSerial = pFrom->GetSerial();
            nToSerial = pTo->GetSerial();
        }
        pLog->m_dwRefItemID = GObj_Cast(pTo)->GetRefObjID();
        if (StringCchPrintfA(szText, sizeof(szText), "%d : Serial Change %I64d -> %I64d",
                             pLog->m_dw64, nFromSerial, nToSerial) != S_OK)
            return AssertFalse();
        break;
    }

    case 12:
        BSAssertFail();
        break;

    case 13:
    {
        if (!pFrom || !pTo)
            return AssertFalse();
        WORD wTo = (WORD)pTo->GetStockCount();
        WORD wFrom = (WORD)pFrom->GetStockCount();
        pLog->m_dwData = MakeLong(wTo, wFrom);
        pLog->m_dwRefItemID = GObj_Cast(pFrom)->GetRefObjID();
        break;
    }

    case 14:
        if (pLog->m_abyStorageOpFromTo[0] == 0 && pLog->m_abyStorageOpFromTo[2] >= 13 && pLog->m_abyStorageOpFromTo[3] >= 13)
            return FALSE;
        break;

    case 15:
        if (!pFrom)
            return AssertFalse();
        SetItemRefAndData(pLog, pFrom);
        break;

    case 16:
        pLog->m_dwData = pLog->m_dw64;
        // fall through
    case 73:
        pLog->m_dwRefItemID = (DWORD)pLog->m_n68;
        break;

    case 22:
    case 23:
    case 117:
    case 118:
    {
        CGObjPC* pPC = static_cast<CGObjPC*>(pChar);
        __int64 nValue = byOperation <= 23 ? pPC->m_nChestGold : pPC->m_nGuildChestGold;
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d,%I64d", nValue,
                             GetRemainGold(pChar)) != S_OK)
            return AssertFalse();
        CopyValueToGold(pLog);
        break;
    }

    case 30:
    case 31:
    case 114:
    {
        BOOL bPicked = byOperation == 30 || byOperation == 114;
        if (bPicked && pLog->m_abyStorageOpFromTo[3] == 0xFE)
        {
            // Gold: logged from 10000 on, with the position from 100001 on.
            if (dwValue < 10000)
                return FALSE;
            if (pTo)
                BSAssertFail();
            pLog->m_dwRefItemID = (DWORD)(DWORD_PTR)pItem;
            pLog->m_dwData = dwValue;
            if (StringCchPrintfA(szText, sizeof(szText), "%I64d", GetRemainGold(pChar)) != S_OK)
                return AssertFalse();
            if (dwValue > 100000)
                FormatPosition(&pLog->m_strPos, (CGObj*)pChar);
            break;
        }
        CGItem* pDropItem = bPicked ? pTo : pItem;
        if (!pDropItem)
        {
            strcpy_s(szText, sizeof(szText),
                     bPicked ? "0,Unknown,picked item == NULL" : "0,failed to drop item");
            pLog->m_dwRefItemID = dwValue;
            pLog->m_dwData = 0;
            break;
        }
        if (!GObj_Cast(pDropItem)->IsEquip())
        {
            std::string strName(pDropItem->GetDropper(), 0, std::string::npos);
            if (!IsLoggedDropItem(pDropItem))
                return FALSE;
            if (bPicked)
            {
                if (StringCchPrintfA(szText, sizeof(szText),
                                     "%I64d, %I64d -> %I64d, %s, %s, picker[%s]",
                                     pDropItem->ReadID64(), pDropItem->GetSerial64(),
                                     pDropItem->GetSerial(), strName.c_str(), strText.c_str(),
                                     ((CGObj*)pChar)->GetName()) != S_OK)
                    return AssertFalse();
            }
        }
        if (GObj_Cast(pDropItem)->IsEquip())
        {
            std::string strName(pDropItem->GetDropper(), 0, std::string::npos);
            pDropItem->GetText(8, &strText);
            HRESULT hr;
            if (!bPicked)
                hr = StringCchPrintfA(szText, sizeof(szText), "%I64d,%s",
                                      pDropItem->ReadID64(), strText.c_str());
            else
                hr = StringCchPrintfA(szText, sizeof(szText), "%I64d,%s,%s, picker[%s]",
                                      pDropItem->ReadID64(), strName.c_str(),
                                      strText.c_str(), ((CGObj*)pChar)->GetName());
            if (hr != S_OK)
                return AssertFalse();
        }
        pLog->m_dwRefItemID = GObj_Cast(pDropItem)->GetRefObjID();
        pLog->m_dwData = pDropItem->GetRecord()->Data;
        SetLogSerial(pLog, pDropItem->GetSerial());
        if (GObj_Cast(pDropItem)->IsCashItem() || GObj_Cast(pDropItem)->IsElixir() || GObj_Cast(pDropItem)->IsEquip())
            FormatPosition(&pLog->m_strPos, (CGObj*)pChar);
        break;
    }

    case 32:
    {
        // The parameter is the item that was paid with; +18 is the STORAGE_UPDATE of the
        // operation (LogStorageUpdate).
        if (!pTo)
            return AssertFalse();
        DWORD dwPaidRefID = 0;
        if (pParamItem)
            dwPaidRefID = GObj_Cast(pParamItem)->GetRefObjID();
        if (GObj_Cast(pTo)->IsSpecialty())
        {
            BYTE byTrijobLevel =
                static_cast<CGObjPC*>(pChar)->m_Trijob.GetLevel();    // +0x1FB4
            if (StringCchPrintfA(szText, sizeof(szText), "%I64d, Trader JobLvl: %d",
                                 GetRemainGold(pChar), byTrijobLevel) != S_OK)
                return AssertFalse();
        }
        else
        {
            if (StringCchPrintfA(szText, sizeof(szText), "RemainGold : %I64d",
                                 GetRemainGold(pChar)) != S_OK)
                return AssertFalse();
            const GObjPCTokenMap& tokens = static_cast<CGObjPC*>(pChar)->m_mapToken;
            if (((const STORAGE_UPDATE*)pLog->m_dwData)->m_byOperation == 43 && tokens.size())
            {
                std::string strTokens;
                strTokens = ", RemainToken : ";
                for (GObjPCTokenMap::const_iterator it = tokens.begin(); it != tokens.end(); ++it)
                {
                    char szToken[0x400];
                    szToken[0] = 0;
                    DWORD dwKind = it->first;
                    std::vector<GOBJPC_TOKEN> vecTokens(it->second);
                    int nTotal = 0;
                    int nCount = (int)vecTokens.size();
                    for (int i = 0; i < nCount; ++i)
                        nTotal += vecTokens[i].nCount;
                    if (dwKind >= 6 && dwKind <= 10)
                    {
                        if (StringCchPrintfA(szToken, sizeof(szToken),
                                             s_apszTokenSumFormat[dwKind - 6], nTotal) != S_OK)
                            return AssertFalse();
                    }
                    strTokens += szToken;
                }
                if (StringCchCatA(szText, sizeof(szText), strTokens.c_str()) != S_OK)
                    return AssertFalse();
            }
        }
        pLog->m_dwData = MakeLong((WORD)dwPaidRefID, (WORD)pLog->m_dw64);
        pLog->m_dwRefItemID = GObj_Cast(pTo)->GetRefObjID();
        break;
    }

    case 33:
    {
        DWORD dwPaidRefID = 0;
        if (pParamItem)
            dwPaidRefID = GObj_Cast(pParamItem)->GetRefObjID();
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d", GetRemainGold(pChar)) != S_OK)
            return AssertFalse();
        pLog->m_dwData = MakeLong((WORD)dwPaidRefID, (WORD)dwValue);
        pLog->m_dwRefItemID = (DWORD)(DWORD_PTR)pItem;
        pLog->m_strDesc = szText;
        pLog->m_strDesc += ", ";
        pFrom->AppendText(&pLog->m_strDesc);
        break;
    }

    case 34:
        // Gold: logged from 10000 on, with the position from 100001 on.
        if (pLog->m_n68 < 10000)
            return FALSE;
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d", GetRemainGold(pChar)) != S_OK)
            return AssertFalse();
        pLog->m_dwData = (DWORD)pLog->m_n68;
        pLog->m_dwRefItemID = 3;
        if (pLog->m_dwData > 100000)
            FormatPosition(&pLog->m_strPos, (CGObj*)pChar);
        break;

    case 35:
    {
        const DWORD* pdw = static_cast<CGObjPC*>(pChar)->m_adw2188;
        if (StringCchPrintfA(szText, sizeof(szText), "%d/%d,%d", pdw[0], pdw[1], pdw[2]) != S_OK)
            return AssertFalse();
        pLog->m_dwData = pLog->m_dw64;
        pLog->m_dwRefItemID = GObj_Cast(pTo)->GetRefObjID();
        break;
    }

    case 40:
    case 41:
        if (byOperation == 40)
        {
            if (!pTo)
                return AssertFalse();
            pLog->m_dwRefItemID = GObj_Cast(pTo)->GetRefObjID();
        }
        else
        {
            pLog->m_dwRefItemID = (DWORD)(DWORD_PTR)pItem;
            if (pLog->m_dw78 == 8 && dwValue == 2)
            {
                // The parameter is the token kind (low WORD) and the old count (high WORD).
                DWORD_PTR dwToken = (DWORD_PTR)pParam;
                WORD wKind = LOWORD(dwToken);
                if (wKind >= 6 && wKind <= 10)
                {
                    if (StringCchPrintfA(szText, sizeof(szText),
                                         s_apszRemainTokenFormat[wKind - 6], HIWORD(dwToken),
                                         pLog->m_dw64) != S_OK)
                        return AssertFalse();
                }
                pLog->m_strDesc = szText;
            }
        }
        pLog->m_dwData = MakeLong((WORD)pLog->m_dw64, (WORD)pLog->m_dw78);
        break;

    case 42:
        if (!pTo)
            return AssertFalse();
        pLog->m_dwRefItemID = GObj_Cast(pTo)->GetRefObjID();
        break;

    case 50:
    case 51:
        if (!pOther || !GObj_Cast(pOther)->IsPC())
            return AssertFalse();
        if (StringCchPrintfA(szText, sizeof(szText), "%s", ((CGObj*)pOther)->GetName()) != S_OK)
            return AssertFalse();
        FormatPosition(&pLog->m_strPos, (CGObj*)pChar);
        break;

    case 53:
        pLog->m_dwData = pLog->m_dw64;
        // fall through
    case 52:
    case 70:
        FormatPosition(&pLog->m_strPos, (CGObj*)pChar);
        break;

    case 54:
        if (!pFrom)
            return AssertFalse();
        if (GObj_Cast(pFrom)->IsEquip())
        {
            pLog->m_strDesc.clear();
            pFrom->GetText(8, &pLog->m_strDesc);
        }
        SetItemRefAndData(pLog, pFrom);
        break;

    case 55:
        pLog->m_dwRefItemID = (DWORD)pLog->m_n68;
        break;

    case 56:
    case 59:
    case 60:
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d", GetRemainGold(pChar)) != S_OK)
            return AssertFalse();
        CopyValueToGold(pLog);
        break;

    case 57:
    {
        CGItem* pDataItem = NULL;
        if (pItem)
        {
            pDataItem = pItem;
            if (GObj_Cast(pItem)->IsEquip())
                pItem->GetText(8, &pLog->m_strDesc);
        }
        pLog->m_dwRefItemID = (DWORD)pLog->m_n68;
        if (pDataItem)
            pLog->m_dwData = pDataItem->GetRecord()->Data;
        break;
    }

    case 58:
        if (!pTo)
            return AssertFalse();
        if (GObj_Cast(pTo)->IsEquip())
            pTo->GetText(8, &pLog->m_strDesc);
        pLog->m_dwRefItemID = (DWORD)pLog->m_n68;
        pLog->m_dwData = pTo->GetRecord()->Data;
        break;

    case 71:
        pLog->m_dwData = MakeLong((WORD)pLog->m_n68, (WORD)pLog->m_dw64);
        break;

    case 72:
        if (!pFrom)
            return AssertFalse();
        if (GObj_Cast(pFrom)->IsEquip())
        {
            pFrom->GetText(8, &strText);
            if (StringCchCopyA(szText, sizeof(szText), strText.c_str()) != S_OK)
                return AssertFalse();
        }
        else
        {
            if (StringCchPrintfA(szText, sizeof(szText), "%d", (WORD)pFrom->GetStockCount()) != S_OK)
                return AssertFalse();
        }
        pLog->m_dwRefItemID = GObj_Cast(pFrom)->GetRefObjID();
        CopyValueToGold(pLog);
        break;

    case 74:
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d", pLog->m_n70) != S_OK)
            return AssertFalse();
        CopyValueToGold(pLog);
        break;

    case 75:
    case 77:
    case 141:
    case 143:
    {
        // The item replaces the from slot item for the rent info.
        if (!pItem)
            return AssertFalse();
        pFrom = pItem;
        std::string strName("unknown(?)");
        if (pOther)
            strName = ((CGObj*)pOther)->GetName();
        HRESULT hr;
        if (byOperation == 75 || byOperation == 141)
        {
            hr = StringCchPrintfA(szText, sizeof(szText), "%I64d,%s", GetRemainGold(pChar),
                                  strName.c_str());
        }
        else if (GObj_Cast(pItem)->IsEquip())
        {
            std::string strItem;
            pItem->GetText(8, &strItem);
            hr = StringCchPrintfA(szText, sizeof(szText), "%I64d,%s,%s", GetRemainGold(pChar),
                                  strName.c_str(), strItem.c_str());
        }
        else
        {
            hr = StringCchPrintfA(szText, sizeof(szText), "%I64d,%s,%d", GetRemainGold(pChar),
                                  strName.c_str(), pLog->m_dw64);
        }
        if (hr != S_OK)
            return AssertFalse();
        pLog->m_dwRefItemID = GObj_Cast(pItem)->GetRefObjID();
        CopyValueToGold(pLog);
        break;
    }

    case 80:
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d", GetRemainGold(pChar)) != S_OK)
            return AssertFalse();
        CopyValueToGold(pLog);
        pLog->m_dwRefItemID = pLog->m_dw64;
        break;

    case 90: case 91: case 130: case 131: case 132: case 134: case 136: case 137: case 148:
    case 113:
        if (!pFrom)
            return AssertFalse();
        pFrom->GetText(byOperation == 113 ? 12 : 8, &pLog->m_strDesc);
        pLog->m_dwRefItemID = GObj_Cast(pFrom)->GetRefObjID();
        pLog->m_dwData = pLog->m_dw64;
        break;

    case 112:
        if (!pFrom)
            return AssertFalse();
        pFrom->GetText(8, &pLog->m_strDesc);
        pLog->m_dwRefItemID = GObj_Cast(pFrom)->GetRefObjID();
        pLog->m_dwData = pLog->m_dw64;
        // The original pushes all 64 bits of +68; %d prints the low DWORD.
        if (StringCchPrintfA(szText, sizeof(szText), "%s,%d", pLog->m_strDesc.c_str(),
                             (DWORD)pLog->m_n68) != S_OK)
            return AssertFalse();
        pLog->m_strDesc.clear();
        break;

    case 133:
    case 135:
        if (!pFrom)
            return AssertFalse();
        pFrom->GetText(8, &pLog->m_strDesc);
        pLog->m_dwRefItemID = GObj_Cast(pFrom)->GetRefObjID();
        if (StringCchPrintfA(szText, sizeof(szText), "%s#%d#%d", pLog->m_strDesc.c_str(),
                             pLog->m_dw64, (DWORD)pLog->m_n68) != S_OK)
            return AssertFalse();
        pLog->m_strDesc.clear();
        break;

    case 110:
    case 121:
    case 122:
    case 123:
        pLog->m_dwRefItemID = pLog->m_dw64;
        pLog->m_dwData = (DWORD)pLog->m_n68;
        if (StringCchPrintfA(szText, sizeof(szText), "%d", (DWORD_PTR)pItem) != S_OK)
            return AssertFalse();
        break;

    case 138:
    case 139:
    {
        // The item is a DWORD block (four counts, the reference ID +10, the rondo +14), the
        // parameter four names.
        const DWORD* pdwRondo = (const DWORD*)pItem;
        const std::string* pNames = (const std::string*)pParam;
        if (pdwRondo && pNames)
        {
            pLog->m_dwRefItemID = pdwRondo[4];
            if (StringCchPrintfA(szText, sizeof(szText),
                                 "Rondo : -%d, Add : %s(%d) %s(%d) %s(%d) %s(%d)", pdwRondo[5],
                                 pNames[0].c_str(), pdwRondo[0], pNames[1].c_str(), pdwRondo[1],
                                 pNames[2].c_str(), pdwRondo[2], pNames[3].c_str(),
                                 pdwRondo[3]) != S_OK)
                return AssertFalse();
            pLog->m_strDesc.clear();
        }
        pLog->m_dwData = pLog->m_dw64;
        break;
    }

    case 151:
    case 152:
        // The item is an AQ_AvatarSpecial job here.
        if (!pItem)
            break;
        pLog->m_dwRefItemID = ((AQ_AvatarSpecial*)pItem)->GetItemRefObjID();
        if (!pLog->m_dwRefItemID)
            BSAssertFail();
        break;

    case 153:
        if (!pItem)
            break;
        pLog->m_dwRefItemID = GObj_Cast(pItem)->GetRefObjID();
        if (!pLog->m_dwRefItemID)
            BSAssertFail();
        break;

    case 154:
        if (!pItem)
            break;
        pLog->m_dwData = pLog->m_dw64;
        pLog->m_dwRefItemID = GObj_Cast(pItem)->GetRefObjID();
        break;

    case 155:
    case 156:
        pLog->m_dwData = MakeLong((WORD)dwValue, (WORD)(DWORD_PTR)pParam);
        if (pFrom && pItem)
            pLog->m_dwRefItemID = GObj_Cast(pItem)->GetRefObjID();
        break;

    case 157:
        if (!pTo)
            break;
        pLog->m_dwRefItemID = GObj_Cast(pTo)->GetRefObjID();
        if (StringCchPrintfA(szText, sizeof(szText), "Active MagicCube!!") != S_OK)
            return AssertFalse();
        pLog->m_strDesc.clear();
        break;

    case 158:
        pLog->m_dwData = MakeLong((WORD)(DWORD_PTR)pParam, (WORD)pLog->m_dw78);
        pLog->m_dwRefItemID = (DWORD)(DWORD_PTR)pItem;
        if (StringCchPrintfA(szText, sizeof(szText), "Stack Count : %d ==> %d", dwValue,
                             dwValue - pLog->m_dw64) != S_OK)
            return AssertFalse();
        pLog->m_strDesc.clear();
        break;

    case 159:
    {
        // The parameter is the kind: 1 socket, 2 / 3 a skill of the item added / erased.
        if (!pItem)
            break;
        if (pFrom)
            pLog->m_dwRefItemID = GObj_Cast(pFrom)->GetRefObjID();
        DWORD_PTR dwKind = (DWORD_PTR)pParam;
        pLog->m_dwData = dwKind;
        HRESULT hr;
        if (dwKind == 1)
        {
            const BYTE* pRef = ((CGObj*)pTo)->Field34_18();
            DWORD dwMax = pRef ? (DWORD)((const RefObjItem*)pRef)->Params[19].Param : 0;
            hr = StringCchPrintfA(szText, sizeof(szText), "Remain hole :(%d/%d)",
                                  pTo->GetBindingOption1(), dwMax);
        }
        else if (dwKind == 2 || dwKind == 3)
        {
            const CReferenceData::RefSkillMap& skills =
                GetSingleton_CGameReferenceData()->m_mapSkill;
            // sub_46C1F0: STL_tree_LowerBound_3 compares the key, so this is find() (an
            // unknown ID gives NULL).
            CReferenceData::RefSkillMap::const_iterator it = skills.find(pLog->m_dw64);
            const RefSkill* pSkill = it == skills.end() ? NULL : it->second;
            // The original pushes all 64 bits of +68; %d prints the low DWORD.
            if (!pSkill)
            {
                const char* pszFormat = dwKind == 2 ?
                    "Insert Skill is Invalid!! [SkillID:%d][Lvl:%d]" :
                    "Erased Skill is Invalid!! [SkillID:%d][Lvl:%d]";
                hr = StringCchPrintfA(szText, sizeof(szText), pszFormat, pLog->m_dw64,
                                      (DWORD)pLog->m_n68);
            }
            else
            {
                const char* pszFormat = dwKind == 2 ?
                    "Insert Skill Info [SkillName:%s][Lvl:%d]" :
                    "Erased Skill Info [SkillName:%s][Lvl:%d]";
                hr = StringCchPrintfA(szText, sizeof(szText), pszFormat,
                                      pSkill->Basic_Name.c_str(), (DWORD)pLog->m_n68);
            }
        }
        else
        {
            break;
        }
        if (hr != S_OK)
            return AssertFalse();
        break;
    }

    case 160:
        if (!pTo)
            return AssertFalse();
        pTo->GetText(8, &pLog->m_strDesc);
        pLog->m_dwRefItemID = GObj_Cast(pTo)->GetRefObjID();
        pLog->m_dwData = (DWORD_PTR)pItem;
        break;

    case 169:
    case 170:
    {
        // The parameter is the open market expansion (slots 27 .. 31).
        if (!pParamItem)
            return AssertFalse();
        pLog->m_dwRefItemID = GObj_Cast(pParamItem)->IsBolt();
        DWORD dwSellCount = GObj_Cast(pParamItem)->IsMPPotion();
        int nSellFee = GObj_Cast(pParamItem)->IsGold();
        DWORD dwEndTime = GObj_Cast(pParamItem)->IsHPPotion();
        if (StringCchPrintfA(szText, sizeof(szText),
                             "Expand Sell Count:%d, DC Sell Fee:%d, End Time:%d", dwSellCount,
                             nSellFee, GetSecondsUntil(dwEndTime)) != S_OK)
            return AssertFalse();
        FormatPosition(&pLog->m_strPos, (CGObj*)pChar);
        break;
    }

    case 100: case 102: case 103: case 104:
        if (!pItem)
            break;
        pLog->m_dwRefItemID = GObj_Cast(pItem)->IsBolt();
        pLog->m_dwData = GObj_Cast(pItem)->IsMPPotion();
        pLog->m_abyStorageOpFromTo[2] = (BYTE)pLog->m_dw64;
        break;

    case 101:
    {
        if (!pItem)
            break;
        const BYTE* pRefObj = (const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(GObj_Cast(pItem)->IsBolt());
        pLog->m_dwRefItemID = GObj_Cast(pItem)->IsBolt();
        pLog->m_dwData = GObj_Cast(pItem)->IsMPPotion();
        DWORD dwPacked;
        if (pLog->m_abyStorageOpFromTo[2] <= 1)
            dwPacked = MakeLong((WORD)GObj_Cast(pItem)->IsElixir(), 0);
        else
            dwPacked = MakeLong((WORD)GObj_Cast(pItem)->IsElixir(),
                                (WORD)(((const RefObjItem*)pRefObj)->Params[2].Param / 1000));
        if ((int)pLog->m_abyStorageOpFromTo[2] > (int)pLog->m_dw64)
            pLog->m_abyStorageOpFromTo[3] = (BYTE)(pLog->m_abyStorageOpFromTo[2] - (BYTE)pLog->m_dw64);
        else
            pLog->m_abyStorageOpFromTo[3] = 0;
        if (StringCchPrintfA(szText, sizeof(szText), "%d,%d(%I64d)", GObj_Cast(pItem)->IsElixir(),
                             dwPacked, pLog->m_n68) != S_OK)
            return AssertFalse();
        break;
    }

    case 111:
        if (!pItem)
            break;
        pLog->m_dwRefItemID = (DWORD)pLog->m_n68;
        pLog->m_n68 = 0;
        pLog->m_dwData = GObj_Cast(pItem)->IsHPPotion();
        break;

    case 125:
    case 126:
    case 127:
    {
        if (!pItem)
            break;
        pLog->m_dwRefItemID = GObj_Cast(pItem)->IsBolt();
        pLog->m_dwData = GObj_Cast(pItem)->IsMPPotion();
        DWORD dwParamValue = GObj_Cast(pItem)->IsElixir();
        DWORD dwEndTime = GObj_Cast(pItem)->IsHPPotion();
        if (StringCchPrintfA(szText, sizeof(szText), "ParamValue : %d, End Time : %d",
                             dwParamValue, GetSecondsUntil(dwEndTime)) != S_OK)
            return AssertFalse();
        pLog->m_strDesc = szText;
        break;
    }

    case 115:
    case 116:
    {
        // A pet (the other character) took or gave the item.
        if (!pItem)
            break;
        if (GObj_Cast(pOther)->IsCOS() != 1)
            BSAssertFail();
        pLog->m_strDesc.clear();
        if (GObj_Cast(pItem)->IsEquip())
            pItem->GetText(8, &pLog->m_strDesc);
        std::string strName(((CGObj*)pOther)->GetName());
        if (!strName.size())
            strName = "NoName";
        if (StringCchPrintfA(szText, sizeof(szText), "%s PET_ID[%d] Name[%s]",
                             pLog->m_strDesc.c_str(), ((CGObjPC*)pOther)->GetCharID(),
                             strName.c_str()) != S_OK)
            return AssertFalse();
        pLog->m_strDesc = szText;
        SetItemRefAndData(pLog, pItem);
        break;
    }
    }

    if (lstrlenA(szText) > 0 && !pLog->m_strDesc.size())
        pLog->m_strDesc = szText;
    return AppendRentInfo(pFrom, pItem, &pLog->m_strDesc, byOperation, pTo);
}

// ---------------------------------------------------------------------------------------------
// Open market goods: the registration time and the goods text (+44, unless it has one) and the
// position of the player (+28). Every text that does not fit asserts and returns FALSE (no log).

BOOL CLogBuilder::FillOpenMarketLog(_LogItem* pLog, openmarket_goods* pGoods, CGObjPC* pPC)
{
    char szText[0x400];
    szText[0] = 0;
    std::string strText;
    switch (pLog->m_abyStorageOpFromTo[1])
    {
    case 0xA3:
    case 0xA4:
    case 0xA8:
    {
        int nDays = 0;
        GM_FormatTimestamp(&strText, &pGoods->RegDate);
        if (pGoods->UseCash)
            nDays = pPC->GetOpenMarketTicketDays();
        if (StringCchPrintfA(szText, sizeof(szText), "(+%d Day),", nDays) != S_OK)
            break;
        strText.append(szText, strlen(szText));
        szText[0] = 0;
        HRESULT hr;
        if (pGoods->m_strItemText.size())
            hr = StringCchCopyA(szText, sizeof(szText), pGoods->m_strItemText.c_str());
        else
            hr = StringCchPrintfA(szText, sizeof(szText), "%d ea", pGoods->SellCnt);
        if (hr != S_OK)
            break;
        strText += szText;
        szText[0] = 0;
        if (StringCchPrintfA(szText, sizeof(szText), "%s", strText.c_str()) != S_OK)
            break;
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        return FinishOpenMarketLog(pLog, szText);
    }
    case 0xA5:
        GM_FormatTimestamp(&strText, &pGoods->RegDate);
        if (StringCchPrintfA(szText, sizeof(szText), ",%s", GObj_Cast(pPC)->GetCharName()) != S_OK)
            break;
        strText += szText;
        szText[0] = 0;
        if (StringCchPrintfA(szText, sizeof(szText), "%s", strText.c_str()) != S_OK)
            break;
        // No position for this operation.
        return FinishOpenMarketLog(pLog, szText);
    case 0xA6:
    {
        GM_FormatTimestamp(&strText, &pGoods->RegDate);
        if (StringCchPrintfA(szText, sizeof(szText), ",%s,", pGoods->CharName16.c_str()) != S_OK)
            break;
        strText += szText;
        szText[0] = 0;
        CInstancePC* pRecord = pPC->GetRecord();
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d,", pRecord->RemainGold) != S_OK)
            break;
        strText += szText;
        szText[0] = 0;
        HRESULT hr;
        if (pGoods->m_strItemText.size())
            hr = StringCchCopyA(szText, sizeof(szText), pGoods->m_strItemText.c_str());
        else
            hr = StringCchPrintfA(szText, sizeof(szText), "%d ea", pGoods->SellCnt);
        if (hr != S_OK)
            break;
        strText += szText;
        szText[0] = 0;
        if (StringCchPrintfA(szText, sizeof(szText), "%s", strText.c_str()) != S_OK)
            break;
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        return FinishOpenMarketLog(pLog, szText);
    }
    case 0xA7:
    {
        __int64 nTotal = pGoods->Price + (pGoods->Deposit - pGoods->SellFee);
        pLog->m_dwGoldLow = (DWORD)nTotal;
        pLog->m_dwGoldHigh = (DWORD)(nTotal >> 32);
        if (StringCchPrintfA(szText, sizeof(szText), "%I64d,%I64d,%I64d", pGoods->Price,
                             pGoods->Deposit, pGoods->SellFee) != S_OK)
            break;
        strText += szText;
        szText[0] = 0;
        if (StringCchPrintfA(szText, sizeof(szText), "%s", strText.c_str()) != S_OK)
            break;
        FormatPosition(&pLog->m_strPos, (CGObj*)pPC);
        return FinishOpenMarketLog(pLog, szText);
    }
    default:
        BSAssertFail();
        return FinishOpenMarketLog(pLog, szText);
    }
    BSAssertFail();
    return FALSE;
}

BOOL CLogBuilder::FinishOpenMarketLog(_LogItem* pLog, const char* pszText)
{
    if (lstrlenA(pszText) > 0 && !pLog->m_strDesc.size())
        pLog->m_strDesc.assign(pszText, strlen(pszText));
    return TRUE;
}

// ---------------------------------------------------------------------------------------------
// transaction

transaction::transaction(DWORD dwOwnerID, WORD wOpcode)
{
    m_fTimeout = 30.0f;
    m_fElapsed = 0.0f;
    m_wOpcode = wOpcode;
    m_dwOwnerID = dwOwnerID;
}

transaction::~transaction()
{
}

void transaction::OnTimeout()
{
    CGObjChar* pOwner = GetOwner();
    if (pOwner && GObj_Cast(pOwner)->IsPC() && pOwner->GetObjectID() == m_dwOwnerID)
    {
        LogPrintf(0x1000000, "DISCONNECT FROM transaction::OnTimeout() ");
        ((CGObjPC*)pOwner)->Disconnect(4);
    }
}

void transaction::OnFailure(WORD /*wError*/)
{
    CGObjChar* pOwner = GetOwner();
    if (pOwner)
        ((CGObjPC*)pOwner)->SendError(m_wOpcode, 0x1811);
}

CGObjChar* transaction::GetOwner()
{
    return CGame::FindObjectByID(m_dwOwnerID);
}

void transaction::Dump()
{
    LogPrintf(0x2000000, "unknown");
}

// ---------------------------------------------------------------------------------------------
// trs_wait_response

trs_wait_response::trs_wait_response(DWORD dwOwnerID, WORD wOpcode)
    : transaction(dwOwnerID, wOpcode)
{
    m_fTimeout = 30.0f;
    m_dwSubjectID = 0;
    m_dwRequester = 0;
    m_dwTarget = 0;
    m_byQueryType = 0xFF;
    m_dwParam3 = 0;
    m_dwParam2 = 0;
    m_dwParam1 = 0;
    m_GuildJob.m_b00 = 0;
    m_GuildJob.m_b01 = 0;
    m_GuildJob.m_dw04 = 0;
    m_GuildJob.m_dw08 = 0;
}

void trs_wait_response::Fail(WORD wError)
{
    switch (m_byQueryType)
    {
    case 1:
        GetSingleton_CTradeMgr()->CloseTradeSession(0, m_dwSubjectID, wError);
        break;
    case 2:
    case 3:
        GetSingleton_CPartyManager();
        CPartyManager::OnTrsFailed(this, wError);
        break;
    case 4:
    case 7:
    case 8:
        break;
    case 5:
    case 6:
    case 10:
        GetSingleton_CGuildManager();
        CGuildManager::OnTrsFailed(this, wError);
        break;
    case 9:
        // BUG(GS-311): the error is cut to its low byte (0x680E of the timeout becomes 0x0E).
        GetSingleton_CTrainingCampManager();
        CTrainingCampManager::OnTrsFailed(this, (WORD)(BYTE)wError);
        break;
    default:
        BSAssertFail();
        break;
    }
}

void trs_wait_response::OnTimeout()
{
    switch (m_byQueryType)
    {
    case 1:
        Fail(0x1826);
        break;
    case 2:
    case 3:
        Fail(0x2C10);
        break;
    case 4:
    case 7:
    case 8:
        break;
    case 5:
    case 6:
    case 10:
        Fail(0x4C10);
        break;
    case 9:
        Fail(0x680E);
        break;
    default:
        BSAssertFail();
        break;
    }
}

void trs_wait_response::OnFailure(WORD wError)
{
    Fail(wError);
}

void trs_wait_response::OnSuccess(CMsg* pMsg)
{
    CGObjChar* pTarget = CGame::FindObjectByID(m_dwTarget);
    if (!pTarget)
    {
        switch (m_byQueryType)
        {
        case 1:
            GetSingleton_CTradeMgr()->CloseTradeSession(0, m_dwSubjectID, 0x1820);
            break;
        case 2:
        case 3:
            GetSingleton_CPartyManager();
            CPartyManager::OnTrsFailed(this, 3);
            break;
        case 4:
        case 8:
            break;
        case 5:
        case 6:
        case 10:
            GetSingleton_CGuildManager();
            CGuildManager::OnTrsFailed(this, 3);
            break;
        case 7:
            GetSingleton_CGameWorldMgr()->OnTrsFailed(this);
            break;
        case 9:
            GetSingleton_CTrainingCampManager();
            CTrainingCampManager::OnTrsFailed(this, 3);
            break;
        default:
            BSAssertFail();
            break;
        }
        pMsg->SkipRemaining();
        return;
    }

    BYTE byAnswer = pMsg->ReadForwardOnly<BYTE>();
    switch (m_byQueryType)
    {
    case 1:
        if (GObj_Cast(pTarget)->GetLifeState() != 1)
        {
            GetSingleton_CTradeMgr()->CloseTradeSession(0, m_dwSubjectID, 0x1840);
            return;
        }
        if (byAnswer != 1)
        {
            GetSingleton_CTradeMgr()->CloseTradeSession(0, m_dwSubjectID, 0x1828);
            return;
        }
        if (!m_dwTarget || !m_dwSubjectID)
            BSAssertFail();
        GetSingleton_CTradeMgr()->EstablishTradeSession(m_dwTarget, m_dwSubjectID);
        break;
    case 2:
    case 3:
        GetSingleton_CPartyManager();
        CPartyManager::OnWaitResponse(this, byAnswer);
        break;
    case 4:
    case 8:
        // The resurrection: the target accepted and is dead.
        if (byAnswer && GObj_Cast(pTarget)->GetLifeState() == 2)
        {
            GetSingleton_CLogBuilder()->LogChar(NULL, (CGObjPC*)pTarget, 0x15, 3,
                                                m_dwRequester);
            pTarget->ReturnToTown(1);
            if (m_dwParam1)
                GObj_Cast(pTarget)->OffsetExpPoint(0, m_dwParam1, 0, 0, 0, 0);
            if (m_dwParam2 || m_dwParam3)
                pTarget->Recover((int)m_dwParam2, (int)m_dwParam3, (WORD)8);
            if (m_dwParam4)
            {
                // sub_46C1F0: find in the skill map +0x888 (STL_tree_LowerBound_3 compares the
                // key, an unknown ID gives NULL).
                const CReferenceData::RefSkillMap& skills =
                    GetSingleton_CGameReferenceData()
                        ->m_mapSkill;
                CReferenceData::RefSkillMap::const_iterator it = skills.find((DWORD)m_dwParam4);
                const RefSkill* pSkill = it == skills.end() ? NULL : it->second;
                if (pSkill)
                    pTarget->m_SkillBlock.UseSkill(pSkill, 0, 0);
                else
                    BSAssertFail();
            }
            CTrainingCampCommon* pCamp = static_cast<CGObjPC*>(pTarget)->m_pTrainingCamp;
            if (pCamp && pCamp->IsMemberLeader(((CGObjPC*)pTarget)->GetCharID()) == 1)
                static_cast<CTrainingCamp*>(pCamp)->RefreshLeaderHonorBuffs();
        }
        break;
    case 5:
    case 6:
    case 10:
        GetSingleton_CGuildManager();     // only asserted
        CGuildManager::OnWaitResponse(this, byAnswer);
        break;
    case 7:
        GetSingleton_CGameWorldMgr()->OnWaitResponse(this, byAnswer);
        break;
    case 9:
        GetSingleton_CTrainingCampManager();     // only asserted
        CTrainingCampManager::OnWaitResponse(this, byAnswer);
        break;
    default:
        BSAssertFail();
        break;
    }
}

int trs_wait_response::Request()
{
    CGObjChar* pTarget = CGame::FindObjectByID(m_dwTarget);
    if (!pTarget)
        return 0;
    if (m_byQueryType == 0xFF)
        BSAssertFail();
    CMsg* pMsg = ((CGObjPC*)pTarget)->AllocClientMsg(0x3080);
    pMsg->WriteBytes(&m_byQueryType, 1);
    pMsg->WriteBytes(&m_dwRequester, 4);
    switch (m_byQueryType)
    {
    case 1:
    case 5:
    case 6:
        break;
    case 2:
    case 3:
        WriteBYTE(pMsg, (DWORD)m_dwParam1);
        break;
    case 4:
    case 8:
        if (GObj_Cast(pTarget)->GetLifeState() != 2)
        {
            g_pBSNet->ReleaseMsg(pMsg);
            return 0;
        }
        break;
    case 7:
        ((const sGameWorldCreateParam*)m_dwParam1)->WriteToMsg(pMsg);
        break;
    case 9:
    {
        std::string strName;
        CGObjChar* pRequester = CGame::FindObjectByID(m_dwRequester);
        if (pRequester)
            strName = GObj_Cast((CGObjPC*)pRequester)->GetCharName();
        *pMsg << strName.c_str();
        break;
    }
    case 10:
    {
        std::string strName;
        CGuild* pGuild = GetSingleton_CGuildManager()->FindGuild((DWORD)m_dwSubjectID);
        if (pGuild)
            pGuild->GetName(strName);
        *pMsg << strName.c_str();
        m_GuildJob.Write(pMsg);
        break;
    }
    default:
        BSAssertFail();
        break;
    }
    ((CGObjPC*)pTarget)->SendClientMsg(pMsg);
    return 1;
}

void trs_wait_response::Dump()
{
    DumpQueryType("trs_wait_response [querytype: %d]", m_byQueryType);
}

// ---------------------------------------------------------------------------------------------
// trs_sm_partyjob

trs_sm_partyjob::trs_sm_partyjob(DWORD dwOwnerID)
    : trs_wait_response(dwOwnerID, 0xB866)
{
    m_fTimeout = 30.0f;
}

trs_sm_partyjob::~trs_sm_partyjob()
{
    switch (m_byQueryType)
    {
    case 0:
        if (m_dwParam2)
            delete (sPartyMember*)m_dwParam2;
        if (m_dwParam3)
            delete (sPartyMember*)m_dwParam3;
        break;
    case 2:
    case 10:
    case 11:
    case 12:
    case 13:
        break;
    default:
        BSAssertFail();
        break;
    }
    m_dwParam3 = 0;
    m_dwParam2 = 0;
}

void trs_sm_partyjob::OnTimeout()
{
    GetSingleton_CPartyManager();
    CPartyManager::OnTrsFailed(this, 0x2C10);
}

void trs_sm_partyjob::OnFailure(WORD wError)
{
    GetSingleton_CPartyManager();
    CPartyManager::OnTrsFailed(this, wError);
}

void trs_sm_partyjob::OnSuccess(CMsg* pMsg)
{
    switch (m_byQueryType)
    {
    case 0:
        pMsg->ReadDword(m_dwSubjectID);
        break;
    case 2:
        break;
    case 10:
        *pMsg >> m_Entry.m_dwID;
        m_dwSubjectID = m_Entry.m_dwID;
        pMsg->SkipRemaining();
        break;
    case 11:
    case 12:
        pMsg->SkipRemaining();
        break;
    case 13:
        m_Msg.Reset(0);
        m_Msg.CopyPayloadFrom(pMsg, 1);
        pMsg->SkipRemaining();
        break;
    default:
        BSAssertFail();
        break;
    }
    if (!m_dwSubjectID)
        BSAssertFail();
    GetSingleton_CPartyManager()->OnJobResult(this);
}

int trs_sm_partyjob::Request()
{
    CMsg* pMsg = NewShardRequest(this, 0x7866);
    switch (m_byQueryType)
    {
    case 0:
        WriteBYTE(pMsg, (DWORD)m_dwParam1);
        if (!m_dwParam2 || !m_dwParam3)
            BSAssertFail();
        if (!m_dwParam2)
            BSAssertFail();
        ((sPartyMember*)m_dwParam2)->m_Info.Write(pMsg, PARTY_MEMBER_ALL);
        ((sPartyMember*)m_dwParam3)->m_Info.Write(pMsg, PARTY_MEMBER_ALL);
        break;
    case 2:
    {
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        if (m_dwParam2 || m_dwParam3)
            BSAssertFail();
        CGObjPC* pPC = CGame::FindPCByJID(m_dwTarget);
        if (!pPC)
            BSAssertFail();
        sPartyMember member;
        member.FillFromPC(pPC);
        member.m_Info.Write(pMsg, PARTY_MEMBER_ALL);
        break;
    }
    case 10:
        WriteDWORD(pMsg, m_dwRequester);
        m_Entry.WriteToMsg(pMsg);
        *pMsg << m_strText.c_str();
        break;
    case 11:
        WriteDWORD(pMsg, m_dwRequester);
        m_Entry.WriteToMsg(pMsg);
        break;
    case 12:
        WriteDWORD(pMsg, m_dwRequester);
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        break;
    case 13:
        WriteDWORD(pMsg, m_dwRequester);
        WriteBYTE(pMsg, (DWORD)m_dwParam1);
        break;
    default:
        BSAssertFail();
        break;
    }
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

void trs_sm_partyjob::Lock()
{
    switch (m_byQueryType)
    {
    case 0:
    {
        CGObjPC* pRequester = CGame::FindPCByJID(m_dwRequester);
        CGObjPC* pTarget = CGame::FindPCByJID(m_dwTarget);
        if (!pRequester || !pTarget)
            BSAssertFail();
        ((CGObjChar*)pRequester)->SetAsyncQueryPending(1);
        ((CGObjChar*)pTarget)->SetAsyncQueryPending(1);
        break;
    }
    case 2:
        SetPCLockAsserted(CGame::FindPCByJID(m_dwTarget), 1);
        break;
    case 10:
    case 11:
    case 12:
    case 13:
        SetPCLockAsserted(CGame::FindPCByJID(m_dwRequester), 1);
        break;
    default:
        BSAssertFail();
        break;
    }
}

void trs_sm_partyjob::Unlock()
{
    switch (m_byQueryType)
    {
    case 0:
        SetPCLock(m_dwRequester, 0);
        SetPCLock(m_dwTarget, 0);
        break;
    case 2:
        SetPCLock(m_dwTarget, 0);
        break;
    case 10:
    case 11:
    case 12:
    case 13:
        SetPCLock(m_dwRequester, 0);
        break;
    default:
        BSAssertFail();
        break;
    }
}

void trs_sm_partyjob::Dump()
{
    DumpQueryType("trs_sm_partyjob [querytype: %d]", m_byQueryType);
}

// ---------------------------------------------------------------------------------------------
// trs_sm_trainingcampjob

trs_sm_trainingcampjob::trs_sm_trainingcampjob(DWORD dwOwnerID)
    : trs_wait_response(dwOwnerID, 0xBC80)
{
    m_fTimeout = 30.0f;
}

trs_sm_trainingcampjob::~trs_sm_trainingcampjob()
{
    m_dwParam3 = 0;
    m_dwParam2 = 0;
}

void trs_sm_trainingcampjob::OnTimeout()
{
    GetSingleton_CTrainingCampManager();
    CTrainingCampManager::OnTrsFailed(this, 0x680E);
}

void trs_sm_trainingcampjob::OnFailure(WORD wError)
{
    GetSingleton_CTrainingCampManager();
    CTrainingCampManager::OnTrsFailed(this, wError);
}

void trs_sm_trainingcampjob::OnSuccess(CMsg* pMsg)
{
    switch (m_byQueryType)
    {
    case 0:
        pMsg->ReadDword(m_dwParam2);
        break;
    case 16:
        *pMsg >> m_RegInfo.m_dwID;
        m_dwSubjectID = m_RegInfo.m_dwID;
        pMsg->SkipRemaining();
        break;
    case 17:
    case 18:
        pMsg->SkipRemaining();
        break;
    case 19:
        m_Msg.Reset(0);
        m_Msg.CopyPayloadFrom(pMsg, 1);
        pMsg->SkipRemaining();
        break;
    default:
        break;
    }
    GetSingleton_CTrainingCampManager()->OnJobResult(this);
}

int trs_sm_trainingcampjob::Request()
{
    CMsg* pMsg = NewShardRequest(this, 0x7C80);
    switch (m_byQueryType)
    {
    case 0:
        if (!m_dwParam1)
            BSAssertFail();
        WriteDWORD(pMsg, m_dwRequester);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        break;
    case 1:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        break;
    case 2:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, m_dwTarget);
        break;
    case 3:
    case 4:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        WriteBYTE(pMsg, (DWORD)m_dwParam2);
        WriteDWORD(pMsg, (DWORD)m_dwParam3);
        break;
    case 7:
        // Two strings of the caller; the pointers are dropped after the request.
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        *pMsg << (const char*)m_dwParam1;
        *pMsg << (const char*)m_dwParam2;
        m_dwParam2 = 0;
        m_dwParam1 = 0;
        break;
    case 16:
    case 17:
        WriteDWORD(pMsg, m_dwRequester);
        m_RegInfo.WriteToMsg(pMsg);
        break;
    case 18:
        WriteDWORD(pMsg, m_dwRequester);
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        break;
    case 19:
        WriteDWORD(pMsg, m_dwRequester);
        WriteBYTE(pMsg, (DWORD)m_dwParam1);
        break;
    default:
        BSAssertFail();
        break;
    }
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

void trs_sm_trainingcampjob::Lock()
{
    switch (m_byQueryType)
    {
    case 0:
    case 1:
    case 3:
    case 4:
    case 7:
    case 16:
    case 17:
    case 18:
    case 19:
        SetPCLock(m_dwRequester, 1);
        break;
    case 2:
        SetPCLock(m_dwTarget, 1);
        break;
    default:
        BSAssertFail();
        break;
    }
}

void trs_sm_trainingcampjob::Unlock()
{
    switch (m_byQueryType)
    {
    case 0:
    case 1:
    case 3:
    case 4:
    case 7:
        UnlockCounted(this, m_dwRequester,
                      "trs_sm_trainingcampjob::Unlock() - QueryType: %d, RefCount: %d, "
                      "Registered: %d");
        break;
    case 2:
        SetPCLock(m_dwTarget, 0);
        break;
    case 16:
    case 17:
    case 18:
    case 19:
        SetPCLock(m_dwRequester, 0);
        break;
    default:
        BSAssertFail();
        break;
    }
}

void trs_sm_trainingcampjob::Dump()
{
    DumpQueryType("trs_sm_trainingcampjob [querytype: %d]", m_byQueryType);
}

// ---------------------------------------------------------------------------------------------
// trs_sm_guildjob

trs_sm_guildjob::trs_sm_guildjob(DWORD dwOwnerID)
    : trs_wait_response(dwOwnerID, 0xB8F7)
{
    m_WarData.m_b00 = 0;
    m_WarData.m_b01 = 0;
    m_WarData.m_dw04 = 0;
    m_WarData.m_dw08 = 0;
    m_fTimeout = 30.0f;
}

trs_sm_guildjob::~trs_sm_guildjob()
{
    m_dwParam3 = 0;
    m_dwParam2 = 0;
}

void trs_sm_guildjob::OnTimeout()
{
    GetSingleton_CGuildManager();
    CGuildManager::OnTrsFailed(this, 0x4C10);
}

void trs_sm_guildjob::OnFailure(WORD wError)
{
    GetSingleton_CGuildManager();
    CGuildManager::OnTrsFailed(this, wError);
}

void trs_sm_guildjob::OnSuccess(CMsg* pMsg)
{
    if (m_byQueryType == 0)
        pMsg->ReadDword(m_dwParam2);
    else if (m_byQueryType == 43)
        pMsg->ReadDword(m_dwParam1);
    GetSingleton_CGuildManager()->OnJobResult(this);
}

int trs_sm_guildjob::Request()
{
    CMsg* pMsg = NewShardRequest(this, 0x78F7);
    switch (m_byQueryType)
    {
    case 0:
        if (m_strName.empty() || !m_dwParam1)
            BSAssertFail();
        WriteDWORD(pMsg, m_dwRequester);
        *pMsg << m_strName.c_str();
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        break;
    case 1:
    case 16:
    case 19:
    case 30:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        break;
    case 2:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, m_dwTarget);
        break;
    case 3:
    case 36:
    case 43:
    case 46:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        WriteBYTE(pMsg, (DWORD)m_dwParam2);
        break;
    case 9:
    case 21:
    case 39:
    case 41:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        break;
    case 10:
        // Two strings of the caller; the pointers are dropped after the request.
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        *pMsg << (const char*)m_dwParam1;
        *pMsg << (const char*)m_dwParam2;
        m_dwParam2 = 0;
        m_dwParam1 = 0;
        break;
    case 11:
    case 17:
    case 42:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        WriteDWORD(pMsg, (DWORD)m_dwParam2);
        break;
    case 20:
    {
        // The pairs of the vector of the caller (+34), at most 255.
        const GuildJobPairVector* pVec = (const GuildJobPairVector*)m_dwParam1;
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        if (pVec->size() > 0xFF)
            BSAssertFail();
        WriteBYTE(pMsg, (DWORD)pVec->size());
        for (GuildJobPairVector::const_iterator it = pVec->begin(); it != pVec->end(); ++it)
        {
            WriteDWORD(pMsg, it->dw0);
            WriteDWORD(pMsg, it->dw4);
        }
        break;
    }
    case 33:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        *pMsg << (const char*)m_dwParam1;
        break;
    case 37:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, m_dwTarget);
        *pMsg << m_strText.c_str();
        break;
    case 38:
    case 40:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        pMsg->WriteBytes(m_abData, sizeof(m_abData));
        break;
    case 44:
        WriteDWORD(pMsg, (DWORD)m_dwSubjectID);
        WriteDWORD(pMsg, (DWORD)m_dwParam2);
        break;
    case 50:
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        WriteDWORD(pMsg, (DWORD)m_dwParam2);
        m_WarData.Write(pMsg);
        break;
    default:
        BSAssertFail();
        break;
    }
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

void trs_sm_guildjob::Lock()
{
    CGObjPC* pPC;
    switch (m_byQueryType)
    {
    case 0: case 1: case 3: case 9: case 10: case 11: case 16: case 17: case 19: case 20:
    case 21: case 30: case 33: case 36: case 42: case 43: case 44: case 46:
        // A player who left in between is not locked.
        pPC = CGame::FindPCByJID(m_dwRequester);
        if (pPC)
            ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
        break;
    case 2:
        pPC = CGame::FindPCByJID(m_dwTarget);
        if (pPC)
            ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
        break;
    case 37: case 38: case 39: case 40: case 41: case 50:
        break;
    default:
        BSAssertFail();
        break;
    }
}

void trs_sm_guildjob::Unlock()
{
    switch (m_byQueryType)
    {
    case 0: case 1: case 3: case 9:
        UnlockCounted(this, m_dwRequester,
                      "trs_sm_guildjob::Unlock() - QueryType: %d, RefCount: %d, Registered: %d");
        break;
    case 2:
        SetPCLock(m_dwTarget, 0);
        break;
    case 10: case 11: case 16: case 17: case 19: case 20: case 21: case 30: case 33: case 36:
    case 42: case 43: case 44: case 46:
        SetPCLock(m_dwRequester, 0);
        break;
    case 37: case 38: case 39: case 40: case 41: case 50:
        break;
    default:
        BSAssertFail();
        break;
    }
}

void trs_sm_guildjob::Dump()
{
    DumpQueryType("trs_sm_guildjob [querytype: %d]", m_byQueryType);
}

// ---------------------------------------------------------------------------------------------
// trs_sm_messengerjob

trs_sm_messengerjob::trs_sm_messengerjob(DWORD dwOwnerID)
    : trs_wait_response(dwOwnerID, 0xBB06)
{
}

trs_sm_messengerjob::~trs_sm_messengerjob()
{
    m_dwParam3 = 0;
    m_dwParam2 = 0;
    m_strTo.clear();
    m_strText.clear();
}

void trs_sm_messengerjob::OnTimeout()
{
    GetSingleton_CMessengerMgr()->OnTrsFailed(this, 0x640A);
}

void trs_sm_messengerjob::OnFailure(WORD wError)
{
    GetSingleton_CMessengerMgr()->OnTrsFailed(this, wError);
}

void trs_sm_messengerjob::OnSuccess(CMsg* pMsg)
{
    GetSingleton_CMessengerMgr()->OnJobResult(this, pMsg);
}

int trs_sm_messengerjob::Request()
{
    CMsg* pMsg = NewShardRequest(this, 0x7B06);
    switch (m_byQueryType)
    {
    case 2:
        WriteDWORD(pMsg, m_dwRequester);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        break;
    case 3:
        WriteDWORD(pMsg, m_dwRequester);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        *pMsg << m_strTo.c_str();
        *pMsg << m_strText.c_str();
        break;
    case 7:
    {
        BYTE byCount = (BYTE)m_vecName.size();
        WriteDWORD(pMsg, m_dwRequester);
        WriteDWORD(pMsg, (DWORD)m_dwParam1);
        pMsg->WriteBytes(&byCount, 1);
        for (size_t i = 0; i < m_vecName.size(); ++i)
            *pMsg << m_vecName.at(i).c_str();
        *pMsg << m_strText.c_str();
        break;
    }
    default:
        BSAssertFail();
        break;
    }
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

void trs_sm_messengerjob::Lock()
{
    if (m_byQueryType < 2 || (m_byQueryType > 3 && m_byQueryType != 7))
        BSAssertFail();
}

void trs_sm_messengerjob::Unlock()
{
    if (m_byQueryType < 2 || (m_byQueryType > 3 && m_byQueryType != 7))
        BSAssertFail();
}

// ---------------------------------------------------------------------------------------------
// trs_sm_gameworldjob

trs_sm_gameworldjob::trs_sm_gameworldjob(DWORD dwOwnerID)
    : trs_wait_response(dwOwnerID, 0xBC14)
{
}

trs_sm_gameworldjob::~trs_sm_gameworldjob()
{
    m_dwParam3 = 0;
    m_dwParam2 = 0;
}

void trs_sm_gameworldjob::OnTimeout()
{
    GetSingleton_CGameWorldMgr()->OnTrsFailed(this);
}

void trs_sm_gameworldjob::OnFailure(WORD /*wError*/)
{
    GetSingleton_CGameWorldMgr()->OnTrsFailed(this);
}

void trs_sm_gameworldjob::OnSuccess(CMsg* pMsg)
{
    GetSingleton_CGameWorldMgr()->OnJobResult(this, pMsg);
}

int trs_sm_gameworldjob::Request()
{
    CMsg* pMsg = NewShardRequest(this, 0x7C14);
    if (m_byQueryType == 1)
    {
        WORD wWorldID = (WORD)m_dwParam1;
        WriteDWORD(pMsg, m_dwRequester);
        pMsg->WriteBytes(&wWorldID, 2);
        ((const sGameWorldCreateParam*)m_dwParam2)->CopyTo(m_Param);
        m_Param.WriteToMsg(pMsg);
    }
    else
    {
        BSAssertFail();
    }
    CMainProcess::SendToShardManager(pMsg);
    return 1;
}

void trs_sm_gameworldjob::Lock()
{
    if (m_byQueryType != 1)
    {
        BSAssertFail();
        return;
    }
    CGObjPC* pPC = CGame::FindPCByJID(m_dwRequester);
    if (!pPC)
    {
        BSAssertFail();
        return;
    }
    ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void trs_sm_gameworldjob::Unlock()
{
    if (m_byQueryType != 1)
    {
        BSAssertFail();
        return;
    }
    CGObjPC* pPC = CGame::FindPCByJID(m_dwRequester);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}

void trs_sm_gameworldjob::Dump()
{
    DumpQueryType("trs_sm_gameworldjob [querytype: %d]", m_byQueryType);
}
