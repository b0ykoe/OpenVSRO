#include "SR_GameServer/AsyncQuery.h"

#include "SR_GameServer/AsyncQuery_CharDataLoader.h"

#include "BSLib/Util/DateTimeUtil.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"
#include "ServerCommon/TrainingCampCommon.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/MainProcess.h"

#include <strsafe.h>

#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Lobby.h"
#include "SR_GameServer/WhisperManager.h"
#include "SR_GameServer/TrainingCamp.h"
#include "SR_GameServer/Guild.h"                // CGuildManager::OnQueryDone
#include "SR_GameServer/EventArg.h"
#include "SR_GameServer/GObjCOS.h"

namespace
{

// ---------------------------------------------------------------------------------------------
// AQ_COSManipulator


// The statement buffers of the COS jobs (0xC00 characters).
enum { COS_SQL_SIZE = 0xC00 };

// The object ID (+0x08) of a game object.
inline DWORD GameObj_GetID(DWORD_PTR dwObj)
{
    return ((CGObj*)dwObj)->m_dwGameID;
}

// The COS object of the kinds 4 / 8 / 9 (+0x0C of the target).
inline CGObjChar* COSTarget_GetCOS(DWORD_PTR dwTarget)
{
    return ((COSData*)dwTarget)->m_pCOS;
}

// The record (+0x34) of a game object.
inline CDBRecord* GameObj_GetRecord(DWORD_PTR dwObj)
{
    return ((CGObj*)dwObj)->m_pRecord;
}

// The rent time of a summon item: Params[0] of the item's reference object, in minutes.
inline CTimeSpan SummonItem_GetRentSpan(CGItem* pItem)
{
    const CInstanceItem* pRecord = (const CInstanceItem*)GameObj_GetRecord((DWORD_PTR)pItem);
    const RefObjItem* pRef = static_cast<const RefObjItem*>(pRecord->m_pRefObj);
    return CTimeSpan(0, 0, pRef->Params[0].Param, 0);
}

// The end of the rent into RentEndTime of the record (written directly, no dirty bit).
void SetRentEndTime(CInstanceCOS& cos, CDateTime& dtEnd)
{
    cos.RentEndTime.year = (SQLSMALLINT)dtEnd.GetYear();
    cos.RentEndTime.month = (SQLUSMALLINT)dtEnd.GetMonth();
    cos.RentEndTime.day = (SQLUSMALLINT)dtEnd.GetDay();
    cos.RentEndTime.hour = (SQLUSMALLINT)dtEnd.GetHour();
    cos.RentEndTime.minute = (SQLUSMALLINT)dtEnd.GetMinute();
    cos.RentEndTime.second = (SQLUSMALLINT)dtEnd.GetSecond();
}

}  // namespace

void AQ_CharDataSaver::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwJID = 0;
    m_nNotifyPC = -1;
}

BOOL AQ_CharDataSaver::Init(CGObjPC* pPC, int nArg1, int nArg2)
{
    InitOwner();
    m_nSaved = 0;
    m_listQuery.clear();
    m_nNotifyPC = pPC->IsSaveReportedToPC() ? 1 : 0;
    m_dwJID = GObj_Cast(pPC)->GetJID();
    pPC->BackupDB((INT_PTR)&m_listQuery, nArg1, nArg2);
    return (BOOL)m_listQuery.size();
}

bool AQ_CharDataSaver::Execute()
{
    m_nSaved = 0;
    for (StringList::iterator it = m_listQuery.begin(); it != m_listQuery.end(); ++it)
    {
        if (!it->size())
        {
            BSAssertFail();
            continue;
        }
        InterlockedIncrement(&g_lQueryCount);
        if (!g_pShardDB)
            BSAssertFail();
        int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                           it->c_str(), 0, NULL);
        if ((nResult & ~1) != 0)
            LogPrintf(0x2000000, "AQ_CharDataSaver::DB Query Error(%d): %s", nResult,
                      it->c_str());
        else
            ++m_nSaved;
    }
    return true;
}

void AQ_CharDataSaver::Report(BOOL bSucceeded)
{
    if (m_nNotifyPC == -1 || !m_dwJID)
        BSAssertFail();
    if (!m_nNotifyPC)
    {
        if (!g_pLobby)
            BSAssertFail();
        g_pLobby->OnCharDataSaved(m_dwJID, bSucceeded);
        return;
    }
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, bSucceeded);
}

bool AQ_CharDataSaver::OnComplete()
{
    Report(TRUE);
    return true;
}

bool AQ_CharDataSaver::OnFail()
{
    Report(FALSE);
    return true;
}

// ---------------------------------------------------------------------------------------------
// AQ_TrainingCampQuery

void AQ_TrainingCampQuery::ReleaseId()
{
    COverlapJob::ReleaseId();
    switch (m_nKind)
    {
    case 0:
        {
            if (!g_pShardDB)
                BSAssertFail();
            CDBTable* pTable = g_pShardDB->GetTable(0x18);
            if (!pTable)
            {
                BSAssertFail();
                return;
            }
            CDBObjectList_DetachAndClear(&m_listHonorRank, pTable);
            return;
        }
    case 1:
    case 2:
        return;
    default:
        BSAssertFail();
        return;
    }
}

BOOL AQ_TrainingCampQuery::Init(int nKind, DWORD dwCharID, DWORD dwDonorCharID, BYTE byBuffType,
                                const std::string* pStr, int nRemainBuffPoint)
{
    InitOwner();
    m_nKind = nKind;
    m_dwCharID = dwCharID;
    m_byBuffType = byBuffType;
    m_dwDonorCharID = dwDonorCharID;
    m_str44.assign(*pStr, 0, std::string::npos);
    m_strQuery.clear();

    if (m_nKind == 1)
    {
        if (!g_pTrainingCampManager)
            BSAssertFail();
        CTrainingCampCommon* pCamp =
            g_pTrainingCampManager->FindCampByCharID(m_dwCharID);
        if (!pCamp)
        {
            LogPrintf(0x2000000, "QUERY_UPDATE_EXP_SAVEUP ( NULL == pCamp )");
            return FALSE;
        }
        TrainingCampMember* pMember = pCamp->FindMember(m_dwCharID);
        if (!pMember)
        {
            LogPrintf(0x2000000, "QUERY_UPDATE_EXP_SAVEUP ( NULL == pMember )");
            return FALSE;
        }
        TrainingCampMemberBuffData* pBuff = pMember->GetSaveUpBuff();
        if (!pBuff)
        {
            LogPrintf(0x2000000, "QUERY_UPDATE_EXP_SAVEUP ( NULL == pBuffData )");
            return FALSE;
        }
        if (!pBuff->m_pRecord->BuildUpdate(m_strQuery, -1))
        {
            LogPrintf(0x2000000, "QUERY_UPDATE_EXP_SAVEUP Failed to build update query");
            return FALSE;
        }
    }
    else if (m_nKind == 2)
    {
        if (!g_pTrainingCampManager)
            BSAssertFail();
        CTrainingCampCommon* pCamp =
            g_pTrainingCampManager->FindCampByCharID(m_dwCharID);
        if (!pCamp)
        {
            LogPrintf(0x2000000, "QUERY_UPDATE_EXP_BUFF ( NULL == pCamp )");
            return FALSE;
        }
        TrainingCampMember* pMember = pCamp->FindMember(m_dwCharID);
        if (!pMember)
        {
            LogPrintf(0x2000000, "QUERY_UPDATE_EXP_BUFF ( NULL == pMember )");
            return FALSE;
        }
        TrainingCampMemberBuffData* pBuff;
        if (m_byBuffType)
        {
            pBuff = pMember->FindBuffByDonor(m_dwDonorCharID);
        }
        else
        {
            pBuff = pMember->FindBuffByDonor(m_dwDonorCharID);
            if (!pBuff)
                pBuff = pMember->FindFreeBuff();
        }
        if (!pBuff)
        {
            LogPrintf(0x2000000, "pMember->GetExpBuffData( dwDonorCharID ) / NULL == pBuff");
            return FALSE;
        }
        CInstanceTrainingCampBuffStatus* pRecord = pBuff->m_pRecord;
        if (!pRecord)
        {
            LogPrintf(0x2000000,
                      "pMember->GetExpBuffData( dwDonorCharID ) / NULL == pBuff->m_pBuffData");
            return FALSE;
        }
        // The buff type of the argument, the donor of the job.
        DWORD dwDonor = TrainingCamp_IsBuffWithoutDonor(byBuffType) == 1 ? 0 : m_dwDonorCharID;
        pRecord->SetColumn(&InstanceTrainingCampBuffStatusData::DonorCharID, (int)dwDonor);
        if (nRemainBuffPoint != -1)
        {
            pBuff->m_pRecord->SetColumn(&InstanceTrainingCampBuffStatusData::RemainBuffPoint,
                                        nRemainBuffPoint);
        }
        if (!pBuff->m_pRecord->BuildUpdate(m_strQuery, -1))
        {
            LogPrintf(0x2000000, "QUERY_UPDATE_EXP_BUFF Failed to build update query");
            return FALSE;
        }
    }
    return TRUE;
}

bool AQ_TrainingCampQuery::Execute()
{
    if (m_nKind == 0)
    {
        InterlockedIncrement(&g_lQueryCount);
        if (!g_pShardDB)
            BSAssertFail();
        CDBTable* pTable = g_pShardDB->GetTable(0x18);
        if (!pTable)
        {
            BSAssertFail();
            return false;
        }
        if (pTable->SelectWhere("WHERE CampID IS NOT NULL", 6, &m_listHonorRank, 0))
            return true;
        CDBObjectList_DetachAndClear(&m_listHonorRank, pTable);
        return false;
    }
    if ((unsigned int)(m_nKind - 1) > 1)
    {
        BSAssertFail();
        return false;
    }
    InterlockedIncrement(&g_lQueryCount);
    if (!m_strQuery.size())
        return true;
    int nResult = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(), 7,
                                                       m_strQuery.c_str(), 0, NULL);
    return (nResult & ~1) == 0;
}

bool AQ_TrainingCampQuery::OnComplete()
{
    if (!g_pTrainingCampManager)
        BSAssertFail();
    g_pTrainingCampManager->OnQueryDone(this, TRUE);
    return true;
}

bool AQ_TrainingCampQuery::OnFail()
{
    if (!g_pTrainingCampManager)
        BSAssertFail();
    g_pTrainingCampManager->OnQueryDone(this, FALSE);
    return true;
}

// ---------------------------------------------------------------------------------------------
// AQ_GuildQuery

BOOL AQ_GuildQuery::InitElectionCheck(CGuildMemberGS* pMember, DWORD dwArg)
{
    char szSql[0xC00];

    InitOwner();
    m_nKind = 0;
    m_dwGuildID = GuildMember_GetGuildID(pMember);
    m_dw30 = dwArg;
    // The character ID of the guild master.
    DWORD dwValue = (DWORD)((CGuildCommon*)pMember)->m_pMasterRecord->CharID;
    if (StringCchPrintfA(szSql, 0xC00, "{?=CALL _Guild_Master_Election_Available (%d,%d)}",
                         dwValue, 45))
    {
        BSAssertFail();
        return FALSE;
    }
    m_strQuery.assign(szSql, strlen(szSql));
    return TRUE;
}

void AQ_GuildQuery::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwGuildID = 0;
    m_dw30 = 0;
    m_nResult = 0;
    m_dw3C = 0;
    m_strQuery.clear();
}

bool AQ_GuildQuery::Execute()
{
    if (!m_strQuery.size())
        return false;
    if (m_nKind != 0)
    {
        BSAssertFail();
        return false;
    }
    InterlockedIncrement(&g_lQueryCount);
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 1,
                                                       m_strQuery.c_str(), 3, &m_nResult);
    if ((nResult & ~1) == 0)
        return true;
    LogPrintf(0x2000000, "AQ_GuildQuery::DB Query Error(%d): %s", nResult, m_strQuery.c_str());
    return false;
}

bool AQ_GuildQuery::OnComplete()
{
    if (!g_pGuildManager)
        BSAssertFail();
    CGuildManager::OnQueryDone(this, TRUE);
    return true;
}

bool AQ_GuildQuery::OnFail()
{
    if (!g_pGuildManager)
        BSAssertFail();
    CGuildManager::OnQueryDone(this, FALSE);
    return true;
}

BOOL AQ_GameWorld::Init(INT_PTR nKind, CGObjPC* pPC)
{
    char szSql[0xC00];

    InitOwner();
    m_nKind = (int)nKind;
    if (nKind == 0)
    {
        WORD wWorldID = (WORD)m_Record.WorldID;
        WORD wLayerID = (WORD)m_Record.LayerID;
        if (wWorldID >= 0xFFFF)
            BSAssertFail();
        if (wWorldID == 0 || wWorldID == 1)
            BSAssertFail();
        std::string strOpened;
        std::string strLastEnter;
        GS_FormatTimestamp(&strOpened, &m_Record.OpenedTime);
        GS_FormatTimestamp(&strLastEnter, &m_Record.LastEnterTime);
        if (StringCchPrintfA(szSql, sizeof(szSql),
                             "{?=CALL _CharInstanceWorldDataUpdate(%d,%d,%d,%d, '%s',%d,%d,%d,%d,"
                             "%d,%d,'%s')}",
                             pPC->GetCharID(), m_Record.DungeonKeyID, wWorldID, wLayerID,
                             strOpened.c_str(), m_Record.RegionID, m_Record.PosX, m_Record.PosY,
                             m_Record.PosZ, m_Record.IsActivated, m_Record.EnterCount,
                             strLastEnter.c_str()))
        {
            BSAssertFail();
            return FALSE;
        }
    }
    else if (nKind == 1)
    {
        if (StringCchPrintfA(szSql, sizeof(szSql),
                             "{?=CALL _CharInstanceWorldDataMarkUpLastWorld(%d,%d,%d,%d)}",
                             pPC->GetCharID(), m_Record.WorldID, m_Record.LayerID, 1))
        {
            BSAssertFail();
            return FALSE;
        }
    }
    else
    {
        // Another kind is refused (the binary takes the uninitialized buffer as its statement).
        return FALSE;
    }
    m_strQuery.assign(szSql, strlen(szSql));
    m_dwJID = GObj_Cast(pPC)->GetJID();
    return TRUE;
}

void AQ_GameWorld::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwJID = 0;
    m_nResult = 0;
    m_dw34 = 0;
    m_strQuery.clear();
    DBRecord_SetColumn(&m_Record, CCharInstanceGameWorldData::s_TableInfo, m_Record.WorldID, 0,
                       0);
    DBRecord_SetColumn(&m_Record, CCharInstanceGameWorldData::s_TableInfo, m_Record.LayerID, 0,
                       2);
}

bool AQ_GameWorld::Execute()
{
    if (!m_strQuery.size())
        return false;
    if ((unsigned int)m_nKind > 1)
    {
        BSAssertFail();
        return false;
    }
    InterlockedIncrement(&g_lQueryCount);
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                       m_strQuery.c_str(), 3, &m_nResult);
    if ((nResult & ~1) == 0)
        return true;
    LogPrintf(0x2000000, "AQ_GameWorld::DB Query Error(%d): %s", nResult, m_strQuery.c_str());
    return false;
}

bool AQ_GameWorld::OnComplete()
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->OnQueryDone(this, TRUE);
    return true;
}

bool AQ_GameWorld::OnFail()
{
    if (!g_pGameWorldMgr)
        BSAssertFail();
    g_pGameWorldMgr->OnQueryDone(this, FALSE);
    return true;
}

// ---------------------------------------------------------------------------------------------
// AQ_BrutalQuery

void AQ_BrutalQuery::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_strQuery.clear();
}

bool AQ_BrutalQuery::Execute()
{
    if (!m_strQuery.size())
        return false;
    InterlockedIncrement(&g_lQueryCount);
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                       m_strQuery.c_str(), 0, NULL);
    if ((nResult & ~1) == 0)
        return true;
    LogPrintf(0x2000000, "AQ_BrutalQuery::DB Query Error(%d): %s", nResult, m_strQuery.c_str());
    return false;
}

BOOL AQ_COSManipulator::Init(DWORD_PTR dwSubject, int nKind, CGObjPC* pPC, DWORD_PTR dwTarget)
{
    char szSql[COS_SQL_SIZE];

    InitOwner();
    DWORD dwCharID = pPC->GetCharID();
    if (!dwCharID)
    {
        BSAssertFail();
        return FALSE;
    }
    if (m_Data.IsEmpty() != 1)
        BSAssertFail();
    m_Data.Release();
    m_vecNewCOS.erase(m_vecNewCOS.begin(), m_vecNewCOS.end());
    m_listQuery.clear();
    m_strQuery.clear();
    m_nKind = nKind;
    m_dwOwnerID = GameObj_GetID((DWORD_PTR)pPC);
    m_dwTarget = dwTarget;
    m_dwSubject = dwSubject;
    m_nItemSerial = 0;

    switch (nKind)
    {
    case COS_OP_ADD_NEW:
        {
            const RefObjChar* pRef = (const RefObjChar*)dwTarget;
            CGItem* pItem = (CGItem*)dwSubject;
            m_COS.InitData();
            DWORD dwItemDBID = 0;
            BYTE byPetOption = 0;
            CDateTime dtRentEnd = CDateTime::GetCurrent();
            BYTE byTypeID4 = (BYTE)((pRef->GetTypeID() >> 11) & 0x1F);
            if (byTypeID4 == 3 || byTypeID4 == 4)
            {
                // The pets of TypeID4 3 / 4 are created without an owner CharID.
                dwCharID = 0;
                if (byTypeID4 == 4)
                    byPetOption = 7;
                else if (byTypeID4 == 3)
                    byPetOption = 1;
                if (pItem)
                {
                    CTimeSpan span = SummonItem_GetRentSpan(pItem);
                    dwItemDBID = (DWORD)GObj_Cast(pItem)->GetID64();
                    m_dwTarget = (DWORD_PTR)pRef;
                    m_dwSubject = GameObj_GetID((DWORD_PTR)pItem);
                    dtRentEnd += span;
                    SetRentEndTime(m_COS, dtRentEnd);
                }
            }
            else if (byTypeID4 == 5)
            {
                CGuild* pGuild = pPC->m_pGuildMember;
                if (!pGuild)
                    BSAssertFail();
                BYTE byOption = CGuild::GetMercenaryCount(pGuild);
                // m_dwSubject still holds the summon item here.
                CGItem* pSummon = (CGItem*)m_dwSubject;
                CTimeSpan span = SummonItem_GetRentSpan(pSummon);
                __int64 nSlot319 = pSummon->GetSerial();
                m_dwSubject = byOption;
                m_nItemSerial = nSlot319;
                dtRentEnd += span;
                SetRentEndTime(m_COS, dtRentEnd);
            }

            m_COS.SetColumn(&InstanceCOSData::RefCharID, pRef->ID);
            m_COS.SetColumn(&InstanceCOSData::HP, pRef->MaxHP);
            // BUG(GS-201): the MP column of the new COS record gets MaxHP; the statement below
            // writes MaxMP.
            m_COS.SetColumn(&InstanceCOSData::MP, pRef->MaxHP);
            m_COS.SetColumn(&InstanceCOSData::KeeperNPC, 0);
            m_COS.SetColumn(&InstanceCOSData::Lvl, pRef->Lvl);
            m_COS.SetColumn(&InstanceCOSData::State, (BYTE)3);
            m_COS.SetColumn(&InstanceCOSData::HGP, (short)10000);
            m_COS.SetColumn(&InstanceCOSData::PetOption, (int)byPetOption);

            WORD wTypeID = pRef->GetTypeID();
            int nInventorySize = pRef->InventorySize;
            if (InstanceRecord_IsCOSTypeID4_3or4(wTypeID) == 1)
            {
                if (RefTypeID_Is(wTypeID, 1, 1, 2, 3, 4))
                    nInventorySize = 0x1C;
                else if (InstanceRecord_IsCOSTypeID4_3(wTypeID))
                    nInventorySize = 0;
                else
                    BSAssertFail();
            }

            if (StringCchPrintfA(szSql, COS_SQL_SIZE,
                                 "{?=CALL _AddNewCOS (%d,%d,%d,%d,%d,%d,1,%d,%d,%d,%d,"
                                 "'%d-%d-%d %d:%d:%d')}",
                                 dwCharID, pRef->ID, pRef->Lvl, pRef->MaxHP, pRef->MaxMP, 10000,
                                 3, nInventorySize, dwItemDBID, byPetOption,
                                 dtRentEnd.GetYear(), dtRentEnd.GetMonth(), dtRentEnd.GetDay(),
                                 dtRentEnd.GetHour(), dtRentEnd.GetMinute(),
                                 dtRentEnd.GetSecond()))
            {
                BSAssertFail();
                return FALSE;
            }
            break;
        }

    case COS_OP_DELETE:
        {
            DWORD dwSubjectCharID = 0;
            m_dwTarget = dwTarget;
            m_dwSubject = 0;
            if (dwSubject)
            {
                dwSubjectCharID = ((CGObjPC*)dwSubject)->GetCharID();
                m_dwSubject = GameObj_GetID(dwSubject);
            }
            if (StringCchPrintfA(szSql, COS_SQL_SIZE, "{?=CALL _DeleteCharCOS (%d,%d,%d)}",
                                 dwCharID, dwTarget, dwSubjectCharID))
            {
                BSAssertFail();
                return FALSE;
            }
            break;
        }

    case COS_OP_2:
        // No statement of its own: refused (the binary takes the uninitialized buffer as the
        // statement).
        return FALSE;

    case COS_OP_LOAD:
        if (!dwSubject)
        {
            BSAssertFail();
            return FALSE;
        }
        m_dwTarget = dwTarget;
        m_dwSubject = GameObj_GetID(dwSubject);
        if (StringCchPrintfA(szSql, COS_SQL_SIZE, "{?=CALL _ChangeCOSState (%d,%d)}", dwTarget,
                             3))
        {
            BSAssertFail();
            return FALSE;
        }
        break;

    case COS_OP_CHANGE_STATE:
    case COS_OP_CHANGE_STATE_8:
        {
            CGObjChar* pCOS = COSTarget_GetCOS(dwTarget);
            DWORD dwCOSID = ((CGObjPC*)pCOS)->GetCharID();
            m_dwTarget = dwCOSID;
            m_dwSubject = 0;
            if (StringCchPrintfA(szSql, COS_SQL_SIZE, "{?=CALL _ChangeCOSState (%d,%d)}", dwCOSID,
                                 (BYTE)dwSubject))
            {
                BSAssertFail();
                return FALSE;
            }
            if (nKind == COS_OP_CHANGE_STATE_8 && !GObj_Cast(COSTarget_GetCOS(dwTarget))->IsSilkPet())
                break;
            m_strQuery.assign(szSql);
            if (m_listQuery.size())
            {
                BSAssertFail();
                m_listQuery.clear();
            }
            pCOS = COSTarget_GetCOS(dwTarget);
            ((CGObjPC*)pCOS)->BackupDB((INT_PTR)&m_listQuery, 12, GameObj_GetID((DWORD_PTR)pCOS));
            return TRUE;
        }

    case COS_OP_UPDATE:
        m_dwTarget = GameObj_GetID(dwTarget);
        if (!((CDBRecord*)dwSubject)->BuildUpdate(m_strQuery, -1))
        {
            BSAssertFail();
            return FALSE;
        }
        return TRUE;

    case COS_OP_UPDATE_HGP:
        m_dwSubject = dwSubject;
        m_dwTarget = GameObj_GetID(dwTarget);
        if (GameObj_GetRecord(dwTarget)->BuildUpdate(m_strQuery, 9))
            return TRUE;
        BSAssertFail();
        LogPrintf(0x1000000, "COS_DATA_GROUP_HGP AQ Failed!");
        return FALSE;

    case COS_OP_UPDATE_RENTTIME:
        m_dwSubject = dwSubject;
        m_dwTarget = ((CInstanceCOS*)dwTarget)->ID;
        if (((CDBRecord*)dwTarget)->BuildUpdate(m_strQuery, -1))
            return TRUE;
        BSAssertFail();
        LogPrintf(0x1000000, "COS_OP_UPDATE_RENTTIME AQ Failed!");
        return FALSE;

    case COS_OP_NAMING:
        {
            m_strName.assign((const char*)dwSubject);
            CGObjChar* pCOS = COSTarget_GetCOS(dwTarget);
            m_dwTarget = GameObj_GetID((DWORD_PTR)pCOS);
            const CInstanceCOS* pRecord = (const CInstanceCOS*)GameObj_GetRecord((DWORD_PTR)pCOS);
            if (StringCchPrintfA(szSql, COS_SQL_SIZE, "{?=CALL _COS_Naming (%d,'%s')}",
                                 pRecord->ID, (const char*)dwSubject))
            {
                BSAssertFail();
                return FALSE;
            }
            break;
        }

    default:
        BSAssertFail();
        return FALSE;
    }

    m_strQuery.assign(szSql);
    return m_strQuery.size() != 0;
}

bool AQ_COSManipulator::Execute()
{
    if (!m_strQuery.size())
    {
        BSAssertFail();
        LogPrintf(0x2000000, "AQ_COSManipulator::DoWork() - nothing to query");
        return false;
    }

    int nResult;
    switch (m_nKind)
    {
    case COS_OP_ADD_NEW:
        {
            BYTE byCount = 1;
            WORD wTypeID = ((const RefObjChar*)m_dwTarget)->GetTypeID();
            if (RefObj_IsGuildMercenary(wTypeID) == 1)
                byCount = (BYTE)m_dwSubject;
            for (BYTE i = 0; i < byCount; ++i)
            {
                m_nResult = 0;
                InterlockedIncrement(&g_lQueryCount);
                if (!g_pShardDB)
                    BSAssertFail();
                nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                               m_strQuery.c_str(), 3, &m_nResult);
                if (nResult & ~1)
                    goto QueryError;
                if (*(int*)&m_nResult <= 0)
                    return false;
                m_vecNewCOS.push_back(*(DWORD*)&m_nResult);
            }
            return true;
        }

    case COS_OP_LOAD:
        m_nResult = 0;
        InterlockedIncrement(&g_lQueryCount);
        nResult = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(), 0,
                                                       m_strQuery.c_str(), 3, &m_nResult);
        if (nResult & ~1)
            goto QueryError;
        if (*(int*)&m_nResult <= 0)
            return false;
        if (!LoadStorage(&m_Data, (DWORD)m_dwTarget))
            return false;
        goto LoadTimedJob;

    case COS_OP_CHANGE_STATE:
    case COS_OP_CHANGE_STATE_8:
        InterlockedIncrement(&g_lQueryCount);
        m_nResult = 0;
        nResult = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(), 0,
                                                       m_strQuery.c_str(), 3, &m_nResult);
        if (nResult & ~1)
            goto QueryError;
        if (*(int*)&m_nResult <= 0)
            return false;
        for (std::list<std::string>::iterator it = m_listQuery.begin(); it != m_listQuery.end();
             ++it)
        {
            InterlockedIncrement(&g_lQueryCount);
            nResult = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(),
                                                           0, it->c_str(), 0, NULL);
            if (nResult & ~1)
            {
                LogPrintf(0x2000000, "AQ_COSManipulator::DB Query Error(%d): %s", nResult,
                          it->c_str());
                return false;
            }
        }
        return true;

    case COS_OP_UPDATE:
    case COS_OP_UPDATE_HGP:
    case COS_OP_UPDATE_RENTTIME:
        InterlockedIncrement(&g_lQueryCount);
        nResult = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(), 0,
                                                       m_strQuery.c_str(), 0, NULL);
        if (nResult & ~1)
            goto QueryError;
        goto LoadTimedJob;

    case COS_OP_NAMING:
        m_nResult = 0;
        InterlockedIncrement(&g_lQueryCount);
        nResult = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(), 0,
                                                       m_strQuery.c_str(), 3, &m_nResult);
        if (nResult & ~1)
            goto QueryError;
        return *(int*)&m_nResult == 1 || *(int*)&m_nResult == -2;

    default:
        m_nResult = 0;
        InterlockedIncrement(&g_lQueryCount);
        if (!g_pShardDB)
            BSAssertFail();
        nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                       m_strQuery.c_str(), 3, &m_nResult);
        if (nResult & ~1)
            goto QueryError;
        if (*(int*)&m_nResult <= 0)
            return false;
        // Never true here (kind 0 has its own case).
        if (m_nKind == COS_OP_ADD_NEW)
            m_COS.SetColumn(&InstanceCOSData::ID, *(int*)&m_nResult);
        return true;
    }

LoadTimedJob:
    if (CharData::LoadTimedJobForPet(&m_Data.m_listTimedJob, (DWORD)m_dwTarget, 0))
        return true;
    LogPrintf(0x2000000,
              "AQ_COSManipulator::DB Query Error For AQ_CharDataLoader::LoadTimedJobForPet");
    return false;

QueryError:
    LogPrintf(0x2000000, "AQ_COSManipulator::DB Query Error(%d): %s", nResult,
              m_strQuery.c_str());
    return false;
}

BOOL AQ_COSManipulator::LoadStorage(CharData* pData, DWORD dwCOSID)
{
    char szProc[COS_SQL_SIZE];
    char szSql[COS_SQL_SIZE];
    char szBindingSql[COS_SQL_SIZE];
    char szRentSql[COS_SQL_SIZE];

    InterlockedIncrement(&g_lQueryCount);
    std::string strNow;
    TIMESTAMP_STRUCT tsNow;
    GM_GetLocalTimestamp(&tsNow);
    GM_FormatTimestamp(&strNow, &tsNow);
    if (StringCchPrintfA(szProc, COS_SQL_SIZE,
                         "{?=CALL _DelExpiredRentItemInStorage (%d, %d,'%s')}", 2, dwCOSID,
                         strNow.c_str()))
    {
        BSAssertFail();
        return FALSE;
    }

    __int64 nReturn = 0;
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0, szProc, 3,
                                                       &nReturn);
    if ((nResult & ~1) != 0 && nResult != SQL_NO_DATA)
    {
        BSAssertFail();
        LogPrintf(0x2000000,
                  "CALL _DelExpiredRentItemInStorage failed!! StorageType[%d],StorageID[%d]", 2,
                  dwCOSID);
        return FALSE;
    }
    if (*(int*)&nReturn < 0)
    {
        BSAssertFail();
        LogPrintf(0x2000000,
                  "%s::%s _DelExpiredRentItemInStorage failed!! StorageType[%d],StorageID[%d]",
                  "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\AsyncQuery.cpp",
                  "AQ_COSManipulator::LoadStorage", 2, dwCOSID);
        return FALSE;
    }

    CDBRecordList listSlot;
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pSlotTable = g_pShardDB->GetTable(8);
    // The results of this format and of the slot select are not checked.
    StringCchPrintfA(szSql, COS_SQL_SIZE,
                     "SELECT SLOT FROM _INVCOS WHERE COSID=%d AND ItemID<>0 AND ItemID IS NOT "
                     "NULL ORDER BY Slot ASC",
                     dwCOSID);
    InterlockedIncrement(&g_lQueryCount);
    std::string strSlotQuery(szSql);
    pSlotTable->SelectCustom(strSlotQuery, 0, &listSlot, 0);
    if (!listSlot.size())
        return TRUE;

    InterlockedIncrement(&g_lQueryCount);
    SlotList_ToVector(&listSlot, &pData->m_vecInventorySlot);
    CDBObjectList_DetachAndClear(&listSlot, pSlotTable);
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pItemTable = g_pShardDB->GetTable(4);
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pBindingTable = g_pShardDB->GetTable(0x33);
    if (!g_pShardDB)
        BSAssertFail();
    CDBTable* pRentTable = g_pShardDB->GetTable(0x34);
    if (StringCchPrintfA(szSql, COS_SQL_SIZE,
                         "SELECT IT.* FROM _InvCOS INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 "
                         "\t\t\t\t\t\t\t\t\t\t\t\t\t\tWHERE INV.COSID=%d AND INV.ItemID IS NOT "
                         "NULL AND INV.ItemID<>0 ORDER BY INV.Slot ASC",
                         dwCOSID) ||
        StringCchPrintfA(szBindingSql, COS_SQL_SIZE,
                         "SELECT BIND.* FROM _InvCOS INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 "
                         "JOIN _BindingOptionWithItem BIND ON IT.ID64=BIND.nItemDBID "
                         "\t\t\t\t\t\t\t\t\t\t\t\t\t\t   WHERE INV.COSID=%d AND INV.ItemID IS "
                         "NOT NULL AND INV.ItemID<>0 ORDER BY INV.Slot ASC",
                         dwCOSID) ||
        StringCchPrintfA(szRentSql, COS_SQL_SIZE,
                         "SELECT R.* FROM _InvCOS INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 JOIN "
                         "_RentItemInfo R ON IT.ID64=R.nItemDBID "
                         "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tWHERE INV.COSID=%d AND INV.ItemID IS NOT "
                         "NULL AND INV.ItemID<>0 ORDER BY INV.Slot ASC",
                         dwCOSID))
    {
        BSAssertFail();
        return FALSE;
    }

    struct SELECT_STEP
    {
        CDBTable*       pTable;
        const char*     pszSql;
        CDBRecordList*  pList;
    };
    const SELECT_STEP aStep[] =
    {
        { pItemTable, szSql, &pData->m_listItem },
        { pBindingTable, szBindingSql, &pData->m_listBindingOption },
        { pRentTable, szRentSql, &pData->m_listRentItemInfo },
    };
    // One string object carries the three statements.
    std::string strQuery;
    for (int i = 0; i < 3; ++i)
    {
        strQuery.clear();
        strQuery.assign(aStep[i].pszSql);
        if (!aStep[i].pTable->SelectCustom(strQuery, 0, aStep[i].pList, 0))
        {
            if (aStep[i].pList->size())
                CDBObjectList_DetachAndClear(aStep[i].pList, aStep[i].pTable);
            return FALSE;
        }
    }
    return TRUE;
}

void AQ_COSManipulator::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwOwnerID = 0;
    m_nKind = -1;
    m_nResult = 0;
    m_dwTarget = 0;
    m_dwSubject = 0;
    m_nItemSerial = 0;
    m_listQuery.clear();
    m_strQuery.clear();
    m_vecNewCOS.erase(m_vecNewCOS.begin(), m_vecNewCOS.end());
    m_Data.Release();
}

bool AQ_COSManipulator::OnComplete()
{
    if (!m_dwOwnerID)
    {
        BSAssertFail();
        return true;
    }
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar)
        ((CGObjPC*)pChar)->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_COSManipulator::OnFail()
{
    if (!m_dwOwnerID)
    {
        BSAssertFail();
        return true;
    }
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar)
        ((CGObjPC*)pChar)->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_COSManipulator::OnPost()
{
    if (!m_dwOwnerID)
        BSAssertFail();
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar)
        pChar->SetAsyncQueryPending(1);
}

void AQ_COSManipulator::OnUnpost()
{
    CGObjChar* pChar = CGame::FindObjectByID(m_dwOwnerID);
    if (pChar && GObj_Cast(pChar)->IsPC() && pChar->m_dwGameID == m_dwOwnerID)
        pChar->SetAsyncQueryPending(0);
}

BOOL AQ_BrutalQuery::Init(const char* pszQuery)
{
    InitOwner();
    m_strQuery.assign(pszQuery, strlen(pszQuery));
    return TRUE;
}

bool AQ_BrutalQuery::Post(const char* pszQuery)
{
    if (lstrlenA(pszQuery) <= 0)
        return false;
    AQ_BrutalQuery* pJob = AQ_BrutalQuery::Alloc();
    if (pJob->Init(pszQuery))
    {
        CMainProcess* pMain = GetSingleton_CMainProcess();
        if (pMain->PostJobToTask(pJob, pMain->m_apOverlapTask[1]))
            return true;
    }
    else
    {
        pJob->ReturnToPool();
    }
    return false;
}

bool AQ_BrutalQuery::Post(const std::string& strQuery)
{
    if (!strQuery.size())
        return false;
    return Post(strQuery.c_str());
}
