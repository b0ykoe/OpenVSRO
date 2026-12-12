#include "SR_GameServer/GObjPC_QuestManager.h"
#include "SR_GameServer/Party.h"             // CParty::OnMemberQuestAccepted / Removed

#include <algorithm>

#include "BSLib/BSDebug.h"
#include "BSLib/Util/DateTimeUtil.h"
#include "BSNet/Msg.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/PoolObject.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"
#include "ServerFramework/ServerDataExtern.h"   // LogPrintf
#include "SR_GameServer/AsyncQuery.h"              // AQ_BrutalQuery
#include "SR_GameServer/AsyncQuery_QuestDataManager.h"
#include "SR_GameServer/InstanceItem.h"             // GameDBJob_Post
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GameEventArg.h"
#include "SR_GameServer/GameExtern.h"              // DBTable_CreateBoundHelper
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPC_Calls.h"
#include "SR_GameServer/QuestManager.h"
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"
#include "SR_GameServer/GObjPCProvidedA.h"
#include "BSLib/DB/Database.h"

// ---------------------------------------------------------------------------------------------
// Defined in part 57 (at the end of this file).

// QuestManager.h: the quest reference manager (g_pQuestManager), its quest / event objects
// (CQuestBase) and g_vecAutoQuest / g_vecEventObject.

// ---------------------------------------------------------------------------------------------
// Provided by GS88: the global event handlers.

// 0xD6A9F0: the event handlers of the game the quest manager fires event 18 to.
extern CEventHandlers* g_pGlobalEventHandlers;

namespace
{

// The quest references of the game reference data (CReferenceData::m_mapQuest, +0x8A0).
typedef CReferenceData::RefQuestMap QuestRefMap;

inline QuestRefMap& GameRef_QuestMap()
{
    return GetSingleton_CGameReferenceData()->m_mapQuest;
}

// A column setter of the _CHARQUEST record: TRUE once written, the assert's result when a
// changed value may not be written (DBTABLE_UPDATE clear).
template <class V>
BOOL QuestRecord_SetColumn(CInstanceQuest* pRecord, V InstanceQuestData::* pColumn,
                           const typename DBRecordValue<V>::Type& value)
{
    if (pRecord->*pColumn != value && !(CInstanceQuest::s_TableInfo.m_dwFlags & DBTABLE_UPDATE))
        return BSAssertFail();
    pRecord->SetColumn(pColumn, value);
    return TRUE;
}

} // namespace

// Status 1, 7 or 8.
BOOL CGObjPC_QuestManager::IsActiveQuest(DWORD dwQuestID)
{
    return GetQuestStatus(dwQuestID) == 1 ||
           GetQuestStatus(dwQuestID) == 7 ||
           GetQuestStatus(dwQuestID) == 8;
}

// The 0x30D5 quest update {2 or 1, quest ID, slot 10 << 4 | achievement count, sub_580AB0, the
// parts of the mask}; the send result, 0 without a message.
BOOL CGObjPC_QuestManager::SendQuestUpdate(sQuestManagerData* pData, BYTE byKind, BYTE byMask)
{
    CGObjPC* pOwner = m_pOwner;
    CMsg* pMsg = pOwner->AllocMsgForPeer(0x30D5);
    if (!pMsg)
        return FALSE;
    BYTE by = byKind;
    pMsg->WriteBytes(&by, 1);
    pMsg->WriteBytes(&pData->m_pQuestRef->ID, 4);
    by = (BYTE)(GetSingleton_CQuestManager()->Sub580A90(pData->GetQuestID()) << 4);
    by |= (BYTE)GetAchievementCount(pData->GetQuestID());
    pMsg->WriteBytes(&by, 1);
    by = GetSingleton_CQuestManager()->Sub580AB0(pData->GetQuestID());
    pMsg->WriteBytes(&by, 1);
    pData->WriteToMsg(pMsg, byMask);
    return pOwner->SendMsgToPeer(pMsg);
}

// The 0x30D5 notice {kind, quest ID} (3: done / failed, 4: abandoned).
void CGObjPC_QuestManager::SendQuestNotice(sQuestManagerData* pData, BYTE byKind)
{
    CGObjPC* pOwner = m_pOwner;
    CMsg* pMsg = pOwner->AllocMsgForPeer(0x30D5);
    if (pMsg)
    {
        BYTE by = byKind;
        pMsg->WriteBytes(&by, 1);
        pMsg->WriteBytes(&pData->m_pQuestRef->ID, 4);
        pOwner->SendMsgToPeer(pMsg);
    }
}

// ---------------------------------------------------------------------------------------------
// The pooled records

sQuestContents::sQuestContents()
{
    m_dwState = 0;
    m_by32 = 1;
}

void sQuestContents::Release()
{
    PoolObject_Release(this, "sQuestContents");
}

sQuestManagerData::sQuestManagerData()
{
    m_dwTimeLimit = 0;
    Reset();
}

void sQuestManagerData::Release()
{
    PoolObject_Release(this, "sQuestManagerData");
}

void sQuestManagerData::Reset()
{
    m_pOwner = NULL;
    m_pQuestRef = NULL;
    m_pRecord = NULL;
    m_nQuestData1 = 0;
    m_nQuestData2 = 0;
    memset(m_ab21, 0, sizeof(m_ab21));
    m_mapContents.clear();
    m_vecNpcID.clear();
    m_dwTimeLimit = (DWORD)-1;
}

void sEventData::Release()
{
    PoolObject_Release(this, "sEventData");
}

void sEventResult::Release()
{
    PoolObject_Release(this, "sEventResult");
}

// sub_56F0F0
sQuestManagerData* sQuestManagerData::New()
{
    return PoolObject_Alloc<sQuestManagerData>();
}

// sub_56F100
void sQuestManagerData::Delete(sQuestManagerData** pp)
{
    PoolObject_FreePtr(*pp);
}

// sub_56F170
sEventData* sEventData::New()
{
    return PoolObject_Alloc<sEventData>();
}

// sub_56F180
void sEventData::Delete(sEventData** pp)
{
    PoolObject_FreePtr(*pp);
}

// sub_56F1D0
sQuestContents* sQuestContents::New()
{
    return PoolObject_Alloc<sQuestContents>();
}

// sub_56F1E0
void sQuestContents::Delete(sQuestContents** pp)
{
    PoolObject_FreePtr(*pp);
}

// sub_56F230
sEventResult* sEventResult::New()
{
    return PoolObject_Alloc<sEventResult>();
}

// sub_56F240
void sEventResult::Delete(sEventResult** pp)
{
    PoolObject_FreePtr(*pp);
}

// ---------------------------------------------------------------------------------------------
// CGObjPC_QuestManager

CGObjPC_QuestManager::CGObjPC_QuestManager()
{
}

CGObjPC_QuestManager::~CGObjPC_QuestManager()
{
}

// sub_56F4F0 (CGObjPC::vf212): every record of the list whose quest the reference
// data has becomes a quest of the player (status 0 records are set to 4 with their quest data
// zero; the active ones and status 4 are announced); the list is emptied, the owner's quest
// block reset (slot 165).
BOOL CGObjPC_QuestManager::Init(CGObjPC* pOwner, void* pQuestList)
{
    std::list<CInstanceQuest*>* pList = (std::list<CInstanceQuest*>*)pQuestList;
    m_pOwner = pOwner;
    for (std::list<CInstanceQuest*>::iterator it = pList->begin(); it != pList->end(); ++it)
    {
        CInstanceQuest* pRecord = *it;
        pRecord->ClearAllDirty();
        QuestRefMap& refs = GameRef_QuestMap();
        QuestRefMap::iterator itRef = refs.find(pRecord->QuestID);
        if (itRef == refs.end())
            continue;
        const RefQuest* pQuestRef = itRef->second;
        if (!pQuestRef)
            continue;

        sQuestManagerData* pData = sQuestManagerData::New();
        pData->m_pOwner = pOwner;
        pData->m_pRecord = pRecord;
        pData->m_pQuestRef = pQuestRef;
        if (pData->m_pRecord->Status == 0)
        {
            pData->m_pRecord->SetColumn(&InstanceQuestData::Status, (BYTE)4);
            pData->m_pRecord->SetColumn(&InstanceQuestData::QuestData1, (__int64)0);
            pData->m_pRecord->SetColumn(&InstanceQuestData::QuestData2, (__int64)0);
        }
        pData->m_nQuestData1 = pData->m_pRecord->QuestData1;
        pData->m_nQuestData2 = pData->m_pRecord->QuestData2;
        memset(pData->m_ab21, 0, sizeof(pData->m_ab21));
        m_mapQuest.insert(QuestMap::value_type(pRecord->QuestID,
                                                                            pData));
        m_listQuest.push_back(pData);

        BYTE byStatus = pData->m_pRecord->Status;
        if (byStatus == 1 || byStatus == 7 || byStatus == 8 || byStatus == 4)
        {
            GetSingleton_CQuestManager()->OnQuestAdded(pData->GetQuestID(), pOwner);
        }
    }
    pList->clear();
    m_pOwner->ResetQuestBlock();
    return TRUE;
}

BOOL CGObjPC_QuestManager::AddAutoQuests()
{
    for (std::vector<CQuestBase*>::iterator it = g_vecAutoQuest.begin();
         it != g_vecAutoQuest.end(); ++it)
    {
        CQuestBase* pQuest = *it;
        if (m_mapQuest.find(pQuest->GetID()) != m_mapQuest.end())
            continue;
        if (m_pOwner->GetLevel() < pQuest->GetMinLevel())
            continue;
        if (PrepareQuestData(pQuest->GetID()))
        {
            BSAssertFail();
            return FALSE;
        }
        UpdateQuestStatus(pQuest->GetID(), 1, 1, 1);
        SaveQuestNow(pQuest->GetID());
        Quest::CQuestManager* pQuestMgr = GetSingleton_CQuestManager();
        CGObjPC* pOwner = m_pOwner;
        pQuestMgr->OnQuestAdded(pQuest->GetID(), pOwner);
    }

    for (std::vector<CQuestBase*>::iterator it = g_vecEventObject.begin();
         it != g_vecEventObject.end(); ++it)
    {
        CQuestBase* pEvent = *it;
        if (m_mapEventData.find(pEvent->GetID()) != m_mapEventData.end())
            continue;
        sEventData* pData = sEventData::New();
        memset(pData->m_abData, 0, sizeof(pData->m_abData));
        m_mapEventData.insert(EventDataMap::value_type(pEvent->GetID(), pData));
        GetSingleton_CQuestManager();
        CGObjPC* pOwner = m_pOwner;
        Quest::CQuestManager::OnEventAdded(pEvent->GetID(), pOwner);
    }
    return TRUE;
}

// sub_56F9A0 (CGObjPC::vf214): every event data, contents, quest (its record back to
// the _CHARQUEST table 10) and event result released, every container emptied, no owner.
void CGObjPC_QuestManager::Clear()
{
    for (EventDataMap::iterator it = m_mapEventData.begin();
         it != m_mapEventData.end(); ++it)
    {
        sEventData* pData = it->second;
        sEventData::Delete(&pData);
    }
    m_mapEventData.clear();

    if (m_mapQuest.size())
    {
        CDBTable* pTable = GetSingleton_CShardDB()->GetTable(10);
        for (QuestMap::iterator it = m_mapQuest.begin();
             it != m_mapQuest.end(); ++it)
        {
            sQuestManagerData* pData = it->second;
            for (sQuestManagerData::ContentsMap::iterator itC = pData->m_mapContents.begin();
                 itC != pData->m_mapContents.end(); ++itC)
            {
                sQuestContents* pContents = itC->second;
                sQuestContents::Delete(&pContents);
            }
            pData->m_mapContents.clear();
            pData->m_vecNpcID.clear();
            ((CDBTable*)pTable)->FreeRecord((CDBRecord*)pData->m_pRecord);
            sQuestManagerData::Delete(&pData);
        }
    }

    m_listQuest.clear();
    m_mapQuest.clear();
    m_mapInsDungeon.clear();

    if (m_mapEventResult.size())
    {
        for (EventResultMap::iterator it = m_mapEventResult.begin();
             it != m_mapEventResult.end(); ++it)
        {
            sEventResult* pResult = it->second;
            sEventResult::Delete(&pResult);
        }
    }
    m_mapEventResult.clear();
    m_mapNpcBlock.clear();
    m_pOwner = NULL;
}

// sub_56FDF0 (CGObjPC::vf320): per quest the quest data into the
// record, then the UPDATE of its dirty group 2 into the list (when one was built).
void CGObjPC_QuestManager::CollectUpdateQueries(std::list<std::string>* pList)
{
    for (QuestMap::iterator it = m_mapQuest.begin();
         it != m_mapQuest.end(); ++it)
    {
        std::string strQuery;
        sQuestManagerData* pData = it->second;
        ((PC_QUEST_DATA_HEAD*)pData)->StoreQuestData();
        ((CDBRecord*)pData->m_pRecord)->BuildUpdate(strQuery, 2);
        if (strQuery.size())
            pList->push_back(strQuery);
    }
}

// sub_56FF50: the quest data of the ID, NULL without one.
BYTE* CGObjPC_QuestManager::FindQuestData(DWORD_PTR dwQuestID)
{
    QuestMap::iterator it = m_mapQuest.find((DWORD)dwQuestID);
    if (it == m_mapQuest.end())
        return NULL;
    return (BYTE*)it->second;
}

// sub_56FFB0: the volatile event data of the ID, NULL without one.
BYTE* CGObjPC_QuestManager::FindVolatileEventData(DWORD dwID)
{
    EventDataMap::iterator it = m_mapEventData.find(dwID);
    if (it == m_mapEventData.end())
        return NULL;
    return (BYTE*)it->second;
}

// sub_570010 (CGObjPC::vf294): the automatic quests added (0
// asserted), then WORD count + the IDs of the quests with status 4, 5 or 6, then BYTE count +
// per other quest {ID, the composite item max (or slot 10) << 4 | achievement count, sub_580AB0,
// the parts of the mask}; then the quest ID vectors of the owner refilled.
void CGObjPC_QuestManager::WriteToStream(CByteStream* pStream)
{
    int nDone = 0;
    BYTE byActive = 0;
    if (!AddAutoQuests())
        BSAssertFail();

    WORD wPosDone = (WORD)pStream->m_nWritePos;
    pStream->Write<WORD>(0);
    for (QuestList::iterator it = m_listQuest.begin();
         it != m_listQuest.end(); ++it)
    {
        sQuestManagerData* pData = *it;
        BYTE byStatus = pData->m_pRecord->Status;
        if (byStatus == 5 || byStatus == 4 || byStatus == 6)
        {
            ++nDone;
            pStream->Write<DWORD>(pData->GetQuestID());
        }
    }
    *(WORD*)(pStream->m_pBuffer + wPosDone) = (WORD)nDone;

    WORD wPosActive = (WORD)pStream->m_nWritePos;
    pStream->Write<BYTE>(0);
    for (QuestList::iterator it = m_listQuest.begin();
         it != m_listQuest.end(); ++it)
    {
        sQuestManagerData* pData = *it;
        BYTE byStatus = pData->m_pRecord->Status;
        if (byStatus == 5 || byStatus == 4 || byStatus == 6)
            continue;

        ++byActive;
        BYTE byMask = 8;
        for (sQuestManagerData::ContentsMap::iterator itC = pData->m_mapContents.begin();
             itC != pData->m_mapContents.end(); ++itC)
        {
            if (itC->second->m_dwState == 1)
            {
                byMask = 0x18;
                break;
            }
        }
        if (pData->m_dwTimeLimit != (DWORD)-1)
            byMask |= 4;
        if (pData->HasNpcIDs())
            byMask |= 0x40;

        pStream->Write<DWORD>(pData->GetQuestID());
        CGObjPC* pOwner = m_pOwner;
        BYTE byMax;
        if (pOwner->IsQuestByCompositeItem(pData->GetQuestID()))
            byMax = pOwner->GetMaxCountOfQuestByCompositeItem(pData->GetQuestID());
        else
            byMax = GetSingleton_CQuestManager()->Sub580A90(pData->GetQuestID());
        BYTE by = (BYTE)(GetAchievementCount(pData->GetQuestID()) |
                         (byMax << 4));
        pStream->Write<BYTE>(by);
        by = GetSingleton_CQuestManager()->Sub580AB0(pData->GetQuestID());
        pStream->Write<BYTE>(by);
        pData->WriteToStream(pStream, byMask);
    }
    *(BYTE*)(pStream->m_pBuffer + wPosActive) = byActive;
    FillQuestIDVectors();
}

// sub_5703B0 (CGObjPC slot 111): the contents of the index (new from
// the pool or the existing one) get the text and the values, state 1; unless dwArg9 is set an
// active quest sends its update (mask 0x10, 0x50 with NPC IDs; dwArg9 is tested as a DWORD).
// FALSE without the quest; TRUE with dwArg9 or for an inactive quest, else the send result.
BOOL CGObjPC_QuestManager::UpdateContentsString(DWORD dwQuestID, DWORD dwIndex, DWORD_PTR dwText,
                                                DWORD dwArg4, DWORD dwArg5, DWORD dwArg6,
                                                DWORD dwArg7, DWORD dwArg8, DWORD dwArg9)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    if (!pData)
        return FALSE;

    BYTE byIndex = (BYTE)dwIndex;
    const char* pszText = (const char*)dwText;
    sQuestManagerData::ContentsMap::iterator it = pData->m_mapContents.find(byIndex);
    if (it == pData->m_mapContents.end())
    {
        sQuestContents* pContents = sQuestContents::New();
        pContents->m_by32 = (BYTE)dwArg8;
        pContents->m_strText.assign(pszText, strlen(pszText));
        pContents->m_by25 = (BYTE)dwArg4;
        pContents->m_dw2A = dwArg6;
        pContents->m_dw2E = dwArg7;
        pContents->m_dw26 = dwArg5;
        pContents->m_dwState = 1;
        pData->m_mapContents.insert(sQuestManagerData::ContentsMap::value_type(byIndex,
                                                                               pContents));
    }
    else
    {
        sQuestContents* pContents = it->second;
        pContents->m_by32 = (BYTE)dwArg8;
        pContents->m_strText.assign(pszText, strlen(pszText));
        pContents->m_dwState = 1;
        pContents->m_by25 = (BYTE)dwArg4;
        pContents->m_dw26 = dwArg5;
        pContents->m_dw2A = dwArg6;
        pContents->m_dw2E = dwArg7;
    }

    if (dwArg9)
        return TRUE;
    if (!IsActiveQuest(dwQuestID))
        return TRUE;
    BYTE byMask = 0x10;
    if (pData->HasNpcIDs())
        byMask = 0x50;
    return SendQuestUpdate(pData, 2, byMask);
}

// sub_570650 (CGObjPC slot 113): the time limit of an active quest (or with the no-send flag):
// -1, or bits 20..25 the month, 10..14 the day (hours / 24), 15..19 the hour (hours % 24);
// without the flag the update is sent (mask 4). FALSE without the quest, the send result when
// sent, else TRUE.
BOOL CGObjPC_QuestManager::UpdateTimeLimit(DWORD dwQuestID, DWORD dwHours, DWORD dwMonth,
                                           DWORD dwNoSend)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    if (!pData)
        return FALSE;
    BYTE byNoSend = (BYTE)dwNoSend;
    if (!IsActiveQuest(dwQuestID) && !byNoSend)
        return TRUE;

    int nHours = (int)dwHours;
    if (nHours == -1)
    {
        pData->m_dwTimeLimit = (DWORD)-1;
    }
    else
    {
        int nDays = nHours / 24;
        DWORD dwHourBits = ((nHours + 8 * nDays) << 15) & 0xF8000;
        pData->m_dwTimeLimit = dwHourBits |
                               (((nDays & 0x1F) | (((int)dwMonth & 0x3F) << 10)) << 10);
    }
    if (byNoSend)
        return TRUE;
    return SendQuestUpdate(pData, 2, 4);
}

// sub_5707E0 (CGObjPC slot 112): the start data of the quest (kind 1): mask 8,
// 0x18 when a contents of the indexes 1 .. count has state 1, | 4 with a time limit, | 0x40 with
// NPC IDs. The send result; FALSE without the quest or a message.
BOOL CGObjPC_QuestManager::UpdateStartDataAll(DWORD dwArg1)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwArg1);
    if (!pData)
        return FALSE;

    BYTE byMask = 8;
    // The contents are walked with an iterator (the original reads the indexes 1 .. count
    // through operator[], which inserts a NULL contents for a missing index and reads it).
    for (std::map<BYTE, sQuestContents*>::iterator it = pData->m_mapContents.begin();
         it != pData->m_mapContents.end(); ++it)
    {
        if (it->second && it->second->m_dwState == 1)
        {
            byMask = 0x18;
            break;
        }
    }
    if (pData->m_dwTimeLimit != (DWORD)-1)
        byMask |= 4;
    if (pData->HasNpcIDs())
        byMask |= 0x40;
    return SendQuestUpdate(pData, 1, byMask);
}

// sub_570960 (CGObjPC slot 114): a non-zero NPC ID is appended to an active quest. FALSE
// without the quest, else TRUE.
BOOL CGObjPC_QuestManager::UpdateNpcID(DWORD dwArg1, DWORD dwArg2)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwArg1);
    if (!pData)
        return FALSE;
    if (IsActiveQuest(dwArg1) && dwArg2)
        pData->m_vecNpcID.push_back(dwArg2);
    return TRUE;
}

// sub_5709C0 (CGObjPC slot 103; quest ID, status, notify, keep data): a new status into the
// record. With notify: 4 / 5 / 6 send {3, ID} (status 4 with dwArg4 also clears the quest
// data) and drop the ID from the owner's vectors; 1 / 8 move the ID and any other status sends
// the update (mask 8, 0x48 for 8 with NPC IDs). Without notify: 6 sends {4, ID}, clears the
// quest data and drops the ID; 1 / 8 move it. The send result (0 without a message) where the
// update is sent, the setter's for another status without notify, else TRUE.
BOOL CGObjPC_QuestManager::UpdateQuestStatus(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3, DWORD dwArg4)
{
    DWORD dwQuestID = dwArg1;
    BYTE byStatus = (BYTE)dwArg2;
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    // A quest the player does not have ends here (the original goes on through NULL).
    if (!pData)
    {
        BSAssertFail();
        return FALSE;
    }
    CInstanceQuest* pRecord = pData->m_pRecord;
    if (byStatus == pRecord->Status)
        return TRUE;
    BOOL bSet = QuestRecord_SetColumn(pRecord, &InstanceQuestData::Status, byStatus);

    BOOL bClearData = FALSE;
    if (dwArg3)
    {
        switch (byStatus)
        {
        case 5:
        case 4:
        case 6:
            SendQuestNotice(pData, 3);
            bClearData = (byStatus == 4 && dwArg4);
            goto drop;
        case 1:
            AddAcceptedQuestID(dwQuestID);
            break;
        case 8:
            RemoveAcceptedQuestID(dwQuestID);
            AddCompletedQuestID(dwQuestID);
            byStatus = 8;
            break;
        }

        BYTE byMask = 8;
        if (pData->m_vecNpcID.size() && byStatus == 8)
            byMask = 0x48;
        return SendQuestUpdate(pData, 2, byMask);
    }

    switch (byStatus)
    {
    case 6:
        SendQuestNotice(pData, 4);
        bClearData = TRUE;
        goto drop;
    case 1:
        AddAcceptedQuestID(dwQuestID);
        return TRUE;
    case 8:
        RemoveAcceptedQuestID(dwQuestID);
        AddCompletedQuestID(dwQuestID);
        return TRUE;
    default:
        return bSet;
    }

drop:
    if (bClearData)
    {
        pData->m_pRecord->SetColumn(&InstanceQuestData::QuestData1, (__int64)0);
        pData->m_pRecord->SetColumn(&InstanceQuestData::QuestData2, (__int64)0);
        pData->m_nQuestData1 = 0;
        pData->m_nQuestData2 = 0;
    }
    RemoveAcceptedQuestID(dwQuestID);
    RemoveCompletedQuestID(dwQuestID);
    return TRUE;
}

// sub_570C90: the status of the record, 4 without the quest.
BYTE CGObjPC_QuestManager::GetQuestStatus(DWORD dwQuestID)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    if (!pData)
        return 4;
    return pData->m_pRecord->Status;
}

// ---------------------------------------------------------------------------------------------
// Part 57: the quest records of the manager (new quests, achievement counts, end dates, saving)
// and the quest ID vectors of the owner.

namespace
{

} // namespace

// sub_570CB0 / sub_570F10 / sub_571170: 1 when the player has the quest. Else a new _CHARQUEST
// record of table 10 (InitData; the character ID (slot 224) and the quest ID, start and end time
// now, the achievement count, the quest data 0; the dirty bits reset, then the status), its quest
// data into the map and the list, and the AQ_QuestDataManager operation posted; 0.
int CGObjPC_QuestManager::AddNewQuest(DWORD dwQuestID, BYTE byOp, short nCount, BYTE byStatus)
{
    if (FindQuestData(dwQuestID))
        return 1;

    CInstanceQuest* pRecord = (CInstanceQuest*)GetSingleton_CShardDB()->GetTable(10)->CreateRecord();
    pRecord->InitData();
    pRecord->SetColumn(&InstanceQuestData::CharID, (int)m_pOwner->GetID64());
    pRecord->SetColumn(&InstanceQuestData::QuestID, (int)dwQuestID);
    GM_GetLocalTimestamp(&pRecord->StartTime);
    GM_GetLocalTimestamp(&pRecord->EndTime);
    pRecord->SetColumn(&InstanceQuestData::AchievementCount, nCount);
    pRecord->SetColumn(&InstanceQuestData::QuestData1, (__int64)0);
    pRecord->SetColumn(&InstanceQuestData::QuestData2, (__int64)0);
    pRecord->m_qwDirty = 0;
    pRecord->SetColumn(&InstanceQuestData::Status, byStatus);

    QuestRefMap& refs = GameRef_QuestMap();
    QuestRefMap::iterator itRef = refs.find(dwQuestID);
    const RefQuest* pQuestRef = itRef == refs.end() ? NULL : itRef->second;   // sub_5793B0
    // A quest ID without a reference frees the record and adds nothing (the original keeps the
    // quest data with a NULL reference).
    if (!pQuestRef)
    {
        BSAssertFail();
        GetSingleton_CShardDB()->GetTable(10)->FreeRecord(pRecord);
        return 0;
    }

    sQuestManagerData* pData = sQuestManagerData::New();
    pData->m_pOwner = m_pOwner;
    pData->m_pRecord = pRecord;
    pData->m_nQuestData1 = pRecord->QuestData1;
    pData->m_nQuestData2 = pRecord->QuestData2;
    pData->m_pQuestRef = pQuestRef;
    m_mapQuest.insert(QuestMap::value_type(dwQuestID, pData));
    m_listQuest.push_back(pData);

    AQ_QuestDataManager* pJob = AQ_QuestDataManager::Alloc();       // sub_455F10
    DWORD dwOwnerID = m_pOwner->m_dwGameID;
    DWORD dwCharID = (DWORD)m_pOwner->GetID64();
    pJob->Init(byOp, dwOwnerID, dwCharID, dwQuestID);
    GameDBJob_Post(pJob, 1);
    return 0;
}

// The pools, in the order of their dynamic initializers (0x572AE0, 0x572D60, 0x572FE0, 0x573260;
// the exit functions 0x572BA0, 0x572E20, 0x5730A0, 0x573320).
CChunkAllocatorST<sQuestManagerData> sQuestManagerData::s_Pool(NULL, 0, 500,
                                                               "sQuestManagerData");
CChunkAllocatorST<sEventData> sEventData::s_Pool(NULL, 0, 500, "sEventData");
CChunkAllocatorST<sQuestContents> sQuestContents::s_Pool(NULL, 0, 500, "sQuestContents");
CChunkAllocatorST<sEventResult> sEventResult::s_Pool(NULL, 0, 500, "sEventResult");

// sub_570CB0 (CGObjPC slot 98, AddAutoQuests, sub_4E4D90): operation 0, count 0, status 4.
int CGObjPC_QuestManager::PrepareQuestData(DWORD dwQuestID)
{
    return AddNewQuest(dwQuestID, QUEST_MANAGE_OP_0, 0, 4);
}

// sub_570F10 (slot 99): operation 1, count 0, status 5.
int CGObjPC_QuestManager::PrepareClosedQuestData(DWORD dwQuestID)
{
    return AddNewQuest(dwQuestID, QUEST_MANAGE_OP_1, 0, 5);
}

// sub_571170 (slot 100): operation 2, count 1, status 4.
int CGObjPC_QuestManager::SaveClearQuestNow(DWORD dwQuestID)
{
    return AddNewQuest(dwQuestID, QUEST_MANAGE_OP_2, 1, 4);
}

// sub_5713D0: the achievement count of the quest, 0 without it.
WORD CGObjPC_QuestManager::GetAchievementCount(DWORD dwQuestID)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    if (!pData)
        return 0;
    return (WORD)pData->m_pRecord->AchievementCount;
}

// sub_5713F0: the end time of the quest (zero without it) into pOut; pOut.
void* CGObjPC_QuestManager::GetQuestEndDate(DWORD_PTR dwQuestID, void* pOut)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    if (pData)
        memcpy(pOut, &pData->m_pRecord->EndTime, sizeof(TIMESTAMP_STRUCT));
    else
        memset(pOut, 0, sizeof(TIMESTAMP_STRUCT));
    return pOut;
}

// sub_571450: the achievement count of the quest of the code name; a code name the quest manager
// does not know is logged.
WORD CGObjPC_QuestManager::GetAchievementCountByName(DWORD_PTR dwName)
{
    const char* pszCodeName = (const char*)dwName;
    const BYTE* pQuest = GetSingleton_CQuestManager()->FindQuestByCodeName(pszCodeName);
    if (!pQuest)
    {
        LogPrintf(0x2000000, "QuestCodeName(%s) is not RefQuest in Database.", pszCodeName);
        return 0;
    }
    sQuestManagerData* pData =
        (sQuestManagerData*)FindQuestData((DWORD)((const RefQuest*)pQuest)->ID);
    if (!pData)
        return 0;
    return (WORD)pData->m_pRecord->AchievementCount;
}

// sub_5714B0 (CGObjPC slot 110): the quests of reference IDs up to 10000 whose status is not 4, 5
// or 6 (entries without a reference or record are skipped); 0xFF without an owner.
BYTE CGObjPC_QuestManager::GetRecvQuestCount()
{
    if (!m_pOwner)
        return 0xFF;
    BYTE byCount = 0;
    for (QuestList::iterator it = m_listQuest.begin();
         it != m_listQuest.end(); ++it)
    {
        sQuestManagerData* pData = *it;
        if (!pData || !pData->m_pQuestRef || pData->GetQuestID() > 10000 ||
            !pData->m_pRecord)
        {
            continue;
        }
        BYTE byStatus = pData->m_pRecord->Status;
        if (byStatus != 5 && byStatus != 4 && byStatus != 6)
            ++byCount;
    }
    return byCount;
}

// sub_571520 (CGObjPC slot 108): the end time now, the achievement count + 1 (written without a
// compare). TRUE, the assert's result when the table may not be updated.
BOOL CGObjPC_QuestManager::AddAchievementCount(DWORD dwQuestID)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    // A quest the player does not have ends here (the original goes on through NULL).
    if (!pData)
    {
        BSAssertFail();
        return FALSE;
    }
    GM_GetLocalTimestamp(&pData->m_pRecord->EndTime);
    CInstanceQuest* pRecord = pData->m_pRecord;
    short nCount = (short)(pRecord->AchievementCount + 1);
    if (!(CInstanceQuest::s_TableInfo.m_dwFlags & DBTABLE_UPDATE))
        return BSAssertFail();
    pRecord->m_qwDirty |= 4;
    pRecord->AchievementCount = nCount;
    return TRUE;
}

// sub_571590 (CGObjPC slot 109): the end time now, the achievement count = byCount. The result
// as AddAchievementCount.
BOOL CGObjPC_QuestManager::SetAchievementCount(DWORD dwQuestID, BYTE byCount)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    // A quest the player does not have ends here (the original goes on through NULL).
    if (!pData)
    {
        BSAssertFail();
        return FALSE;
    }
    GM_GetLocalTimestamp(&pData->m_pRecord->EndTime);
    return QuestRecord_SetColumn(pData->m_pRecord, &InstanceQuestData::AchievementCount,
                                    (short)byCount);
}

// sub_571600 (CGObjPC slot 104, AddAutoQuests): the quest data into the record and the UPDATE
// of its dirty group 2 posted as a brutal query. FALSE without the quest, BuildUpdate's result
// for an empty statement, else the post's.
BOOL CGObjPC_QuestManager::SaveQuestNow(DWORD dwQuestID)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    if (!pData)
        return FALSE;
    ((PC_QUEST_DATA_HEAD*)pData)->StoreQuestData();
    std::string strQuery;
    int nResult = ((CDBRecord*)pData->m_pRecord)->BuildUpdate(strQuery, 2);
    if (!strQuery.size())
        return nResult;
    return AQ_BrutalQuery::Post(strQuery);                          // sub_442120
}

// sub_5716E0: per quest of the list the ID into the accepted (status 1 / 7, +0x21F0) or
// completed (8, +0x2200) IDs of the owner, without a duplicate check.
void CGObjPC_QuestManager::FillQuestIDVectors()
{
    for (QuestList::iterator it = m_listQuest.begin();
         it != m_listQuest.end(); ++it)
    {
        sQuestManagerData* pData = *it;
        BYTE byStatus = pData->m_pRecord->Status;
        if (byStatus == 1 || byStatus == 7)
            m_pOwner->m_vec21F0.push_back(pData->GetQuestID());
        else if (byStatus == 8)
            m_pOwner->m_vec2200.push_back(pData->GetQuestID());
    }
}

// sub_571770: the ID into the accepted IDs unless it is there, then the party hears it.
void CGObjPC_QuestManager::AddAcceptedQuestID(DWORD dwQuestID)
{
    std::vector<DWORD>& vec = m_pOwner->m_vec21F0;
    if (std::find(vec.begin(), vec.end(), dwQuestID) != vec.end())
        return;
    vec.push_back(dwQuestID);
    CGObjPC* pOwner = m_pOwner;
    if (pOwner->m_pParty)
        pOwner->m_pParty->OnMemberQuestAccepted(pOwner, dwQuestID);
}

// sub_5717F0: the ID out of the accepted IDs, then the party hears it.
void CGObjPC_QuestManager::RemoveAcceptedQuestID(DWORD dwQuestID)
{
    std::vector<DWORD>& vec = m_pOwner->m_vec21F0;
    std::vector<DWORD>::iterator it = std::find(vec.begin(), vec.end(), dwQuestID);
    if (it == vec.end())
        return;
    vec.erase(it);
    CGObjPC* pOwner = m_pOwner;
    if (pOwner->m_pParty)
        pOwner->m_pParty->OnMemberQuestRemoved(pOwner, dwQuestID);
}

// sub_571880: the ID into the completed IDs unless it is there.
void CGObjPC_QuestManager::AddCompletedQuestID(DWORD dwQuestID)
{
    std::vector<DWORD>& vec = m_pOwner->m_vec2200;
    if (std::find(vec.begin(), vec.end(), dwQuestID) == vec.end())
        vec.push_back(dwQuestID);
}

// sub_5718F0: the ID out of the completed IDs.
void CGObjPC_QuestManager::RemoveCompletedQuestID(DWORD dwQuestID)
{
    std::vector<DWORD>& vec = m_pOwner->m_vec2200;
    std::vector<DWORD>::iterator it = std::find(vec.begin(), vec.end(), dwQuestID);
    if (it != vec.end())
        vec.erase(it);
}

// ---------------------------------------------------------------------------------------------
// Part 57: the quest requests of the player, the NPC interaction blocks, the instance dungeon and
// event result infos.

namespace
{

BOOL IsActiveStatus(BYTE byStatus)
{
    return byStatus == 1 || byStatus == 7 || byStatus == 8;
}

BOOL IsStatus2(BYTE byStatus)
{
    return byStatus == 2;
}

// The first accepted / completed ID of the owner sub_580100 says yes to.
BOOL AnyQuestKeepsJob(std::vector<DWORD>& vec)
{
    for (std::vector<DWORD>::iterator it = vec.begin(); it != vec.end(); ++it)
    {
        if (GetSingleton_CQuestManager()->Sub580100(*it))
            return TRUE;
    }
    return FALSE;
}

} // namespace

// sub_571970 / sub_571A80: the answer (not checked for NULL) to the request of the quest:
// {2, 1} without it, {2, 2} when bAllowed is FALSE (the send result); else {1, ID} and the event
// raised (its result).
INT_PTR CGObjPC_QuestManager::AnswerAndRaise(DWORD dwQuestID, WORD wOpcode,
                                         BOOL (*pfnAllowed)(BYTE byStatus), int nEvent)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    CMsg* pMsg = m_pOwner->AllocMsgForPeer(wOpcode);
    if (!pData)
        return SendAnswer(pMsg, 2, 1);
    if (!pfnAllowed(pData->m_pRecord->Status))
        return SendAnswer(pMsg, 2, 2);
    BYTE byOK = 1;
    pMsg->WriteBytes(&byOK, 1);
    pMsg->WriteBytes(&dwQuestID, 4);
    m_pOwner->SendMsgToPeer(pMsg);
    return RaiseQuestEvent(dwQuestID, nEvent);
}

// The answer {by1, by2} of the quest requests.
int CGObjPC_QuestManager::SendAnswer(CMsg* pMsg, BYTE by1, BYTE by2)
{
    pMsg->WriteBytes(&by1, 1);
    pMsg->WriteBytes(&by2, 1);
    return m_pOwner->SendMsgToPeer(pMsg);
}

// The event of the quest raised as the quest requests do (CQuestManager::OnQuestDataJob,
// sub_5804B0: no player, 0, the owner and the event).
INT_PTR CGObjPC_QuestManager::RaiseQuestEvent(DWORD dwQuestID, int nEvent)
{
    return GetSingleton_CQuestManager()->OnQuestDataJob(dwQuestID, NULL, 0,
                                       m_pOwner, nEvent, 0);
}

// sub_571970 (no callers): 0xB0DB, an active quest (1 / 7 / 8) raises event 23.
int CGObjPC_QuestManager::RequestB0DB(DWORD dwQuestID)
{
    return (int)AnswerAndRaise(dwQuestID, 0xB0DB, IsActiveStatus, 23);
}

// sub_571A80 (no callers): 0xB0D8, a quest of status 2 raises event 7.
int CGObjPC_QuestManager::RequestB0D8(DWORD dwQuestID)
{
    return (int)AnswerAndRaise(dwQuestID, 0xB0D8, IsStatus2, 7);
}

// sub_571B80 (sub_5167D0): the time limit of the quest goes; event 18 of kind 0 to the global
// handlers with (owner, ID) (3: taken, 3 returned). Then 0xB0D9: {2, 2}
// for a quest that is not active, {2, 5} while the owner talks (the send result), else {1, ID},
// event 18 of kind 2 (3: 3 returned) and event 8 raised (its result). 0 without the quest.
INT_PTR CGObjPC_QuestManager::Sub571B80(DWORD dwQuestID)
{
    sQuestManagerData* pData = (sQuestManagerData*)FindQuestData(dwQuestID);
    if (!pData)
        return 0;
    if (pData->m_dwTimeLimit != (DWORD)-1)
        pData->m_dwTimeLimit = (DWORD)-1;

    {
        CGameEventArg arg;
        arg.WritePtr(m_pOwner);
        arg.WriteDWORD(dwQuestID);
        int nResult = g_pGlobalEventHandlers->FireChecked(0, 18, &arg);
        if (nResult == 3)
            return nResult;
    }

    CMsg* pMsg = m_pOwner->AllocMsgForPeer(0xB0D9);
    if (!IsActiveStatus(pData->m_pRecord->Status))
        return SendAnswer(pMsg, 2, 2);
    if (m_pOwner->m_bTalking)
        return SendAnswer(pMsg, 2, 5);

    QuestRefMap& refs = GameRef_QuestMap();
    (void)refs.find(dwQuestID);                                     // sub_5793B0, unused
    BYTE byOK = 1;
    pMsg->WriteBytes(&byOK, 1);
    pMsg->WriteBytes(&dwQuestID, 4);
    m_pOwner->SendMsgToPeer(pMsg);

    // memset_wrap: the argument made again in place.
    CGameEventArg arg;
    arg.WritePtr(m_pOwner);
    arg.WriteDWORD(dwQuestID);
    int nResult = g_pGlobalEventHandlers->FireChecked(2, 18, &arg);
    if (nResult == 3)
        return nResult;
    return RaiseQuestEvent(dwQuestID, 8);
}

// sub_571F10 (CGObjPC slot 165): +0x217C of the owner 0, every active quest (1 / 7 / 8) raises
// event 20.
void CGObjPC_QuestManager::ResetQuestBlock()
{
    m_pOwner->m_dw217C = 0;
    for (QuestList::iterator it = m_listQuest.begin();
         it != m_listQuest.end(); ++it)
    {
        sQuestManagerData* pData = *it;
        if (IsActiveStatus(pData->m_pRecord->Status))
            RaiseQuestEvent(pData->GetQuestID(), 20);
    }
}

// sub_571FB0 (CGObjPC slot 166): the block of the name (a
// std::string) with its value; asserted and 0 when it is there already, else 1.
BYTE CGObjPC_QuestManager::RegisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2)
{
    const std::string& strName = *(const std::string*)dwArg1;
    if (m_mapNpcBlock.find(strName) != m_mapNpcBlock.end())
    {
        BSAssertFail();
        return 0;
    }
    m_mapNpcBlock.insert(NpcBlockMap::value_type(strName, dwArg2));
    return 1;
}

// sub_572080 (CGObjPC slot 167): the block of the name goes
// (another value is asserted); asserted and 0 without it, else 1.
BYTE CGObjPC_QuestManager::UnregisterNPCInteractionBlock(DWORD_PTR dwArg1, DWORD dwArg2)
{
    const std::string& strName = *(const std::string*)dwArg1;
    NpcBlockMap::iterator it = m_mapNpcBlock.find(strName);
    if (it == m_mapNpcBlock.end())
    {
        BSAssertFail();
        return 0;
    }
    if (dwArg2 != it->second)
        BSAssertFail();
    m_mapNpcBlock.erase(it);
    return 1;
}

// sub_572100 (CGObjPC slot 168): 1 when the name has no block.
int CGObjPC_QuestManager::IsInteractionAble(DWORD_PTR dwArg1)
{
    const std::string& strName = *(const std::string*)dwArg1;
    return m_mapNpcBlock.find(strName) == m_mapNpcBlock.end();
}

// sub_572150 (CGObjPC slot 126): the instance dungeon info of the key. TRUE.
BOOL CGObjPC_QuestManager::SetInsDungeonInfo(DWORD dwArg1, DWORD dwArg2)
{
    m_mapInsDungeon[dwArg1] = dwArg2;
    return TRUE;
}

// sub_5721D0 (CGObjPC slot 127): the info of the key, 0 without one.
int CGObjPC_QuestManager::GetInsDungeonInfo(DWORD dwArg1)
{
    InsDungeonMap& mapInfo = m_mapInsDungeon;
    if (mapInfo.find(dwArg1) == mapInfo.end())
        return 0;
    return (int)mapInfo[dwArg1];
}

// sub_572230 (CGObjPC slot 128): the result info of the event (new from the pool for a new
// event). TRUE.
BOOL CGObjPC_QuestManager::SetEventResultInfo(DWORD dwArg1, DWORD dwArg2, DWORD dwArg3)
{
    EventResultMap& mapInfo = m_mapEventResult;
    EventResultMap::iterator it = mapInfo.find(dwArg1);
    if (it == mapInfo.end())
    {
        sEventResult* pResult = sEventResult::New();
        pResult->m_byResult = (BYTE)dwArg3;
        pResult->m_byKind = (BYTE)dwArg2;
        mapInfo.insert(EventResultMap::value_type(dwArg1, pResult));
        return TRUE;
    }
    sEventResult* pResult = it->second;
    pResult->m_byKind = (BYTE)dwArg2;
    pResult->m_byResult = (BYTE)dwArg3;
    return TRUE;
}

// sub_5722D0 (CGObjPC slot 129): the result of the event when its kind matches, else 0.
BYTE CGObjPC_QuestManager::GetEventResultInfo(DWORD dwArg1, DWORD dwArg2)
{
    EventResultMap& mapInfo = m_mapEventResult;
    if (mapInfo.find(dwArg1) == mapInfo.end())
        return 0;
    if (mapInfo[dwArg1]->m_byKind != (BYTE)dwArg2)
        return 0;
    return mapInfo[dwArg1]->m_byResult;
}

// sub_572340 (CGObjPC slot 203, sub_5122B0): 1 when sub_580100 says yes to an
// accepted or completed quest ID of the owner (leaving the job is refused), else 0.
int CGObjPC_QuestManager::Sub572340()
{
    if (AnyQuestKeepsJob(m_pOwner->m_vec21F0))
        return 1;
    if (AnyQuestKeepsJob(m_pOwner->m_vec2200))
        return 1;
    return 0;
}

// ---------------------------------------------------------------------------------------------
// Part 58: the quest data writers. The callers drop what they leave in eax (the last write's
// or the vector erase's internals), so they return nothing here.

namespace
{

// The DWORDs from +26 on; m_by25 is not checked against the three of the record (a larger
// count reads on past the end of the contents).
inline DWORD QuestContents_GetValue(const sQuestContents* pContents, int i)
{
    return (&pContents->m_dw26)[i];
}

}   // namespace

DWORD sQuestManagerData::GetQuestID() const
{
    return m_pQuestRef->ID;
}

BYTE sQuestManagerData::CountChangedContents() const
{
    BYTE byCount = 0;
    for (ContentsMap::const_iterator it = m_mapContents.begin(); it != m_mapContents.end(); ++it)
    {
        if (it->second->m_dwState)
            ++byCount;
    }
    return byCount;
}

// sub_578140
void sQuestManagerData::WriteToStream(CByteStream* pStream, BYTE byMask)
{
    pStream->Write<BYTE>(byMask);
    if (byMask & 0x01)
        BSAssertFail();
    if (byMask & 0x04)
        pStream->Write<DWORD>(m_dwTimeLimit);
    if (byMask & 0x08)
        pStream->Write<BYTE>(m_pRecord->Status);
    if (byMask & 0x10)
    {
        pStream->Write<BYTE>(CountChangedContents());
        for (ContentsMap::iterator it = m_mapContents.begin();
             it != m_mapContents.end(); ++it)
        {
            sQuestContents* pContents = it->second;
            if (!pContents->m_dwState)
                continue;
            pStream->Write<BYTE>(it->first);
            pStream->Write<BYTE>(pContents->m_by32);
            pStream->WriteString(pContents->m_strText.c_str());
            pStream->Write<BYTE>(pContents->m_by25);
            for (int i = 0; i < pContents->m_by25; ++i)
                pStream->Write<DWORD>(QuestContents_GetValue(pContents, i));
            it->second->m_dwState = 0;
        }
    }
    if (byMask & 0x40)
    {
        pStream->Write<BYTE>((BYTE)m_vecNpcID.size());
        for (std::vector<DWORD>::iterator it = m_vecNpcID.begin();
             it != m_vecNpcID.end(); ++it)
        {
            pStream->Write<DWORD>(*it);
        }
        m_vecNpcID.erase(m_vecNpcID.begin(), m_vecNpcID.end());
    }
}

// sub_5785E0: the same into a message (the contents text with CMsg's WORD-length string).
void sQuestManagerData::WriteToMsg(CMsg* pMsg, BYTE byMask)
{
    pMsg->WriteBytes(&byMask, 1);
    if (byMask & 0x01)
        BSAssertFail();
    if (byMask & 0x04)
        pMsg->WriteBytes(&m_dwTimeLimit, 4);
    if (byMask & 0x08)
        pMsg->WriteBytes(&m_pRecord->Status, 1);
    if (byMask & 0x10)
    {
        BYTE byCount = CountChangedContents();
        pMsg->WriteBytes(&byCount, 1);
        for (ContentsMap::iterator it = m_mapContents.begin();
             it != m_mapContents.end(); ++it)
        {
            sQuestContents* pContents = it->second;
            if (!pContents->m_dwState)
                continue;
            pMsg->WriteBytes(&it->first, 1);
            pMsg->WriteBytes(&pContents->m_by32, 1);
            *pMsg << pContents->m_strText;
            pMsg->WriteBytes(&pContents->m_by25, 1);
            for (int i = 0; i < pContents->m_by25; ++i)
                pMsg->WriteBytes(&pContents->m_dw26 + i, 4);
            it->second->m_dwState = 0;
        }
    }
    if (byMask & 0x40)
    {
        BYTE byCount = (BYTE)m_vecNpcID.size();
        pMsg->WriteBytes(&byCount, 1);
        for (std::vector<DWORD>::iterator it = m_vecNpcID.begin();
             it != m_vecNpcID.end(); ++it)
        {
            DWORD dwNpcID = *it;
            pMsg->WriteBytes(&dwNpcID, 4);
        }
        m_vecNpcID.erase(m_vecNpcID.begin(), m_vecNpcID.end());
    }
}
