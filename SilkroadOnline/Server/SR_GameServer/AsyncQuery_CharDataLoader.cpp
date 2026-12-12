#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/MessengerMgr.h"          // CMessengerMgr::FindMessenger (the memo load)

#include "BSLib/Util/DateTimeUtil.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ShardDB.h"
#include "ServerCommon/TableKeeper.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Lobby.h"
#include "SR_GameServer/WhisperManager.h"

#include <strsafe.h>

#include "SR_GameServer/AsyncQuery_ItemXChanger.h"
#include "BSLib/DB/Database.h"
#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/TradeMgr.h"
#include <algorithm>
#include "SR_GameServer/AsyncQuery.h"
#include "BSLib/Util/TimeSpan.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/TrainingCampCommon.h"
#include "SR_GameServer/MainProcess.h"

namespace
{

// ---------------------------------------------------------------------------------------------
// The load (AQ_CharDataLoader::Execute and its helpers)


// The SQL statement buffers of the load (0xC00 characters, StringCchPrintfA_wrap 0x425f70, a
// plain StringCchPrintfA).
enum { LOAD_SQL_SIZE = 0xC00 };

// What CharData::LoadStorage selects per storage kind (the two switches of sub_43D2C0; kind 3
// has none).
struct STORAGE_LOAD_DEF
{
    unsigned int    nSlotTable;     // the slot table of the storage
    const char*     pszSlot;        // its slots
    const char*     pszItem;        // the items (slot 4)
    const char*     pszBinding;     // their binding options (slot 0x33)
    const char*     pszRent;        // their rent infos (slot 0x34)
};

const STORAGE_LOAD_DEF s_aStorageLoad[] =
{
    // CHAR_STORAGE_INVENTORY
    {
        2,
        "SELECT SLOT FROM _INVENTORY WHERE CharID=%d AND ItemID<>0 ORDER BY Slot ASC",
        "SELECT IT.* FROM _Inventory INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 \t\t\t\t\t\t\t"
        "\t\t\t\t\t\t\t\tWHERE INV.CharID=%d AND INV.ItemID<>0 ORDER BY INV.Slot ASC",
        "SELECT BIND.* FROM _Inventory INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 JOIN _Binding"
        "OptionWithItem BIND ON IT.ID64=BIND.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t  WHERE "
        "INV.CharID=%d AND INV.ItemID<>0 ORDER BY INV.Slot ASC",
        "SELECT R.* FROM _Inventory INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 JOIN _RentItemIn"
        "fo R ON IT.ID64=R.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tWHERE INV.CharID=%d AND "
        "INV.ItemID<>0 ORDER BY INV.Slot ASC",
    },
    // CHAR_STORAGE_CHEST
    {
        3,
        "SELECT SLOT FROM _CHEST WHERE UserJID=%d AND ItemID<>0 AND ItemID IS NOT NULL ORDER BY "
        "Slot ASC",
        "SELECT IT.* FROM _Chest C JOIN _ITEMS IT ON C.ItemID=IT.ID64 \t\t\t\t\t\t\t\t\t\t\t"
        "\t\t\t\tWHERE C.UserJID=%d AND C.ItemID IS NOT NULL AND C.ItemID<>0 ORDER BY C.Slot "
        "ASC",
        "SELECT BIND.* FROM _Chest C JOIN _ITEMS IT ON C.ItemID=IT.ID64 JOIN _BindingOptionWi"
        "thItem BIND ON IT.ID64=BIND.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t  WHERE C.UserJI"
        "D=%d AND C.ItemID IS NOT NULL AND C.ItemID<>0 ORDER BY C.Slot ASC",
        "SELECT R.* FROM _Chest C JOIN _ITEMS IT ON C.ItemID=IT.ID64 JOIN _RentItemInfo R ON "
        "IT.ID64=R.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tWHERE C.UserJID=%d AND C.ItemID "
        "IS NOT NULL AND C.ItemID<>0 ORDER BY C.Slot ASC",
    },
    // CHAR_STORAGE_COS
    {
        8,
        "SELECT SLOT FROM _INVCOS WHERE COSID=%d AND ItemID<>0 AND ItemID IS NOT NULL ORDER BY "
        "Slot ASC",
        "SELECT IT.* FROM _InvCOS INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 \t\t\t\t\t\t\t\t\t"
        "\t\t\t\t\t\tWHERE INV.COSID=%d AND INV.ItemID IS NOT NULL AND INV.ItemID<>0 ORDER BY"
        " INV.Slot ASC",
        "SELECT BIND.* FROM _InvCOS INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 JOIN _BindingOpt"
        "ionWithItem BIND ON IT.ID64=BIND.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t  WHERE INV"
        ".COSID=%d AND INV.ItemID IS NOT NULL AND INV.ItemID<>0 ORDER BY INV.Slot ASC",
        "SELECT R.* FROM _InvCOS INV JOIN _ITEMS IT ON INV.ItemID=IT.ID64 JOIN _RentItemInfo "
        "R ON IT.ID64=R.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tWHERE INV.COSID=%d AND INV."
        "ItemID IS NOT NULL AND INV.ItemID<>0 ORDER BY INV.Slot ASC",
    },
    // 3: none (the first switch asserts and fails)
    { 0, NULL, NULL, NULL, NULL },
    // CHAR_STORAGE_GUILD_CHEST
    {
        0x20,
        "SELECT SLOT FROM _GUILDCHEST WHERE GuildID=%d AND ItemID<>0 AND ItemID IS NOT NULL "
        "ORDER BY Slot ASC",
        "SELECT IT.* FROM _GuildChest C JOIN _ITEMS IT ON C.ItemID=IT.ID64 \t\t\t\t\t\t\t\t\t"
        "\t\t\t\t\t\tWHERE C.GuildID=%d AND C.ItemID IS NOT NULL AND C.ItemID<>0 ORDER BY C.S"
        "lot ASC",
        "SELECT BIND.* FROM _GuildChest C JOIN _ITEMS IT ON C.ItemID=IT.ID64 JOIN _BindingOpt"
        "ionWithItem BIND ON IT.ID64=BIND.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t  WHERE C.G"
        "uildID=%d AND C.ItemID IS NOT NULL AND C.ItemID<>0 ORDER BY C.Slot ASC",
        "SELECT R.* FROM _GuildChest C JOIN _ITEMS IT ON C.ItemID=IT.ID64 JOIN _RentItemInfo "
        "R ON IT.ID64=R.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tWHERE C.GuildID=%d AND C.It"
        "emID IS NOT NULL AND C.ItemID<>0 ORDER BY C.Slot ASC",
    },
    // CHAR_STORAGE_AVATAR
    {
        0x2E,
        "SELECT SLOT FROM _INVENTORYFORAVATAR WHERE CharID=%d AND ItemID>0 ORDER BY Slot ASC",
        "SELECT IT.* FROM _InventoryForAvatar INV_AVA JOIN _ITEMS IT ON INV_AVA.ItemID=IT.ID6"
        "4 \t\t\t\t\t\t\t\t\t\t\t\t\t\t\tWHERE INV_AVA.CharID=%d AND INV_AVA.ItemID>0 ORDER B"
        "Y INV_AVA.Slot ASC",
        // BUG(GS-180): the binding option select of the avatar inventory selects the item
        // columns (IT.*) instead of the binding option columns (BIND.*).
        "SELECT IT.* FROM _InventoryForAvatar INV_AVA JOIN _ITEMS IT ON INV_AVA.ItemID=IT.ID6"
        "4 JOIN _BindingOptionWithItem BIND ON IT.ID64=BIND.nItemDBID \t\t\t\t\t\t\t\t\t\t\t"
        "\t\t\t\t  WHERE INV_AVA.CharID=%d AND INV_AVA.ItemID>0 ORDER BY INV_AVA.Slot ASC",
        "SELECT R.* FROM _InventoryForAvatar INV_AVA JOIN _ITEMS IT ON INV_AVA.ItemID=IT.ID64"
        " JOIN _RentItemInfo R ON IT.ID64=R.nItemDBID \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\tWHERE I"
        "NV_AVA.CharID=%d AND INV_AVA.ItemID>0 ORDER BY INV_AVA.Slot ASC",
    },
};

// A select of pszSql into pList (sub_972700, connection 1). On failure the records already in
// pList go back to pTable.
bool SelectIntoOrRelease(CDBTable* pTable, const char* pszSql, CDBRecordList* pList)
{
    std::string strQuery(pszSql);
    if (pTable->SelectCustom(strQuery, 1, pList, 0))
        return true;
    if (pList->size())
        CDBObjectList_DetachAndClear(pList, pTable);
    return false;
}

// The single record of a select (asserts when there are more); the list is emptied.
CDBRecord* TakeSingleRecord(CDBRecordList& list)
{
    if (list.size() != 1)
        BSAssertFail();
    CDBRecord* pRecord = list.front();
    list.clear();
    return pRecord;
}

}  // namespace

AQ_JOB_POOL(AQ_ItemXChanger);

// ---------------------------------------------------------------------------------------------
// TRADE_SIDE / TRADE_INFO

TRADE_SIDE::TRADE_SIDE()
{
    Clear();
}

TRADE_SIDE::~TRADE_SIDE()
{
    Clear();
}

void TRADE_SIDE::Clear()
{
    dwID = 0;
    nGold = 0;
    dwCharID = 0;
    dwStep = 0;
    for (ItemList::iterator it = listItem.begin(); it != listItem.end(); ++it)
    {
        if (*it)
            delete *it;
    }
    listItem.clear();
    strName.clear();
}

bool TRADE_SIDE::CopyTo(TRADE_SIDE* pDest) const
{
    pDest->dwID = dwID;
    pDest->strName.assign(strName, 0, std::string::npos);
    pDest->dwStep = dwStep;
    pDest->nGold = nGold;
    pDest->dwCharID = dwCharID;
    for (ItemList::const_iterator it = listItem.begin(); it != listItem.end(); ++it)
        pDest->listItem.push_back(new trade_item(**it));
    return false;
}

TRADE_INFO::TRADE_INFO()
{
    Reset();
}

void TRADE_INFO::Reset()
{
    dwContextID = 0;
    dwStep = 0;
    for (int i = 0; i < 2; ++i)
        aSide[i].Clear();
    dwSlotIndex = 0;
    nContext = -1;
}

BOOL TRADE_INFO::HasContent() const
{
    BOOL bGold = aSide[0].nGold != 0;
    if (aSide[1].nGold)
        bGold = TRUE;
    return bGold || aSide[1].listItem.size() + aSide[0].listItem.size();
}

bool TRADE_INFO::CopyTo(TRADE_INFO* pDest) const
{
    pDest->dwContextID = dwContextID;
    pDest->dwStep = dwStep;
    pDest->nContext = nContext;
    pDest->dwSlotIndex = dwSlotIndex;
    bool bResult = false;
    for (int i = 0; i < 2; ++i)
        bResult = aSide[i].CopyTo(&pDest->aSide[i]);
    return bResult;
}

AQ_JOB_POOL(AQ_CharDataLoader);

AQ_JOB_POOL(AQ_CharDataSaver);

// ---------------------------------------------------------------------------------------------
// AQ_CharDataLoader

AQ_CharDataLoader::AQ_CharDataLoader()
{
    m_dwJID = 0;
    m_dwCharID = 0;
    m_dw34 = 0;
    m_nType = AQ_TYPE_CHAR_DATA_LOADER;
}

AQ_CharDataLoader::~AQ_CharDataLoader()
{
    AQ_CharDataLoader::ReleaseId();
}

// ---------------------------------------------------------------------------------------------
// AQ_ItemXChanger

AQ_ItemXChanger::AQ_ItemXChanger()
{
    m_nType = AQ_TYPE_ITEM_XCHANGER;
}

AQ_ItemXChanger::~AQ_ItemXChanger()
{
    AQ_ItemXChanger::ReleaseId();
}

AQ_JOB_POOL(AQ_COSManipulator);

AQ_JOB_POOL(AQ_TrainingCampQuery);

AQ_JOB_POOL(AQ_GuildQuery);

AQ_JOB_POOL(AQ_GameWorld);

AQ_JOB_POOL(AQ_BrutalQuery);

AQ_COSManipulator::AQ_COSManipulator()
{
    m_nType = AQ_TYPE_COS_MANIPULATOR;
    m_dwOwnerID = 0;
    m_nKind = -1;
}

AQ_TrainingCampQuery::AQ_TrainingCampQuery()
{
    m_nType = AQ_TYPE_TRAINING_CAMP_QUERY;
    m_nKind = 3;
}

AQ_GuildQuery::AQ_GuildQuery()
{
    m_nType = AQ_TYPE_GUILD_QUERY;
    m_nKind = 1;
    m_dwGuildID = 0;
    m_dw30 = 0;
    m_nResult = 0;
    m_dw3C = 0;
}

AQ_GameWorld::AQ_GameWorld()
{
    m_nType = AQ_TYPE_GAME_WORLD;
    m_nKind = 2;
    m_dwJID = 0;
    m_nResult = 0;
    m_dw34 = 0;
}

AQ_BrutalQuery::AQ_BrutalQuery()
{
    m_nType = AQ_TYPE_BRUTAL_QUERY;
}

void AQ_CharDataLoader::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwJID = 0;
    m_dwCharID = 0;
    m_dw34 = 0;
    m_dwShardID = 0;
    m_nTarget = CHAR_DATA_LOAD_NONE;
    m_Data.Release();
    MemoList_Release(&m_listMemo);
    BlockedWhispererList_Release(&m_listBlocked);
}

void AQ_CharDataLoader::Init(DWORD dwJID, DWORD dwCharID, int nTarget, DWORD_PTR dw34)
{
    if (!dwJID || !dwCharID)
        BSAssertFail();
    if (!m_Data.IsEmpty())
    {
        BSAssertFail();
        m_Data.Release();
    }
    InitOwner();
    m_dwJID = dwJID;
    m_dwCharID = dwCharID;
    m_nTarget = nTarget;
    m_dw34 = dw34;
    m_dwShardID = 0;
    MemoList_Release(&m_listMemo);
    BlockedWhispererList_Release(&m_listBlocked);
}

bool AQ_CharDataLoader::OnComplete()
{
    if (m_nTarget == CHAR_DATA_LOAD_CHAR)
    {
        if (!g_pLobby)
            BSAssertFail();
        g_pLobby->OnCharDataLoadingCompleted(this, TRUE);
        if (!m_listBlocked.size())
            return true;
        if (!g_pLobby)
            BSAssertFail();
        LobbyEntry* pEntry = g_pLobby->Find(m_dwJID);
        const char* pszError;
        int nLine;
        if (!pEntry)
        {
            pszError = "Blocked Whisperer Commit Failed! LobbyEntry is not exists!! (%d)";
            nLine = 1372;
        }
        else if (!pEntry->m_pPC)
        {
            pszError = "Blocked Whisperer Commit Failed! PC is not exists!! (%d)";
            nLine = 1380;
        }
        else
        {
            // Never NULL: the manager is a member of the player.
            WMGR::CWhisperManager* pMgr = &pEntry->m_pPC->m_WhisperMgr;  // +0x1FC0
            if (pMgr)
            {
                for (CDBRecordList::iterator it = m_listBlocked.begin();
                     it != m_listBlocked.end(); ++it)
                {
                    CInstanceBlockedWhispererEntity* pRecord =
                        (CInstanceBlockedWhispererEntity*)*it;
                    if (pRecord)
                        pMgr->AddLoadedName(pRecord->TargetName);
                    else
                        BSAssertFail();
                }
                return true;
            }
            pszError = "Blocked Whisperer Commit Failed! Whipser manager not found!! (%d)";
            nLine = 1388;
        }
        LogPrintf(0x2000000, pszError, nLine);
        BSAssertFail();
        return true;
    }

    if (m_nTarget == CHAR_DATA_LOAD_MEMO)
    {
        if (!m_listMemo.size())
            return true;
        CMessenger* pMessenger = GetSingleton_CMessengerMgr()->FindMessenger(m_dwJID, 0);
        if (pMessenger && pMessenger->TakeMemos(&m_listMemo))
        {
            pMessenger->NotifyUnreadMemos();
            return true;
        }
        if (!g_pShardDB)
            BSAssertFail();
        CDBTable* pTable = g_pShardDB->GetTable(0x15);
        if (pTable)
            CDBObjectList_DetachAndClear(&m_listMemo, pTable);
        return true;
    }

    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_CharDataLoader::OnFail()
{
    switch (m_nTarget)
    {
    case CHAR_DATA_LOAD_CHAR:
        LogPrintf(0x1000000, "Character Data Loading Failed[JID: %d, CharID: %d]", m_dwJID,
                  m_dwCharID);
        break;
    case CHAR_DATA_LOAD_CHEST:
        LogPrintf(0x1000000, "Chest Data Loading Failed[JID: %d, CharID: %d]", m_dwJID,
                  m_dwCharID);
        break;
    case CHAR_DATA_LOAD_COS:
        LogPrintf(0x1000000, "COS Data Loading Failed[JID: %d, CharID: %d]", m_dwJID,
                  m_dwCharID);
        break;
    case CHAR_DATA_LOAD_MEMO:
        LogPrintf(0x1000000, "Load Messenger Memo Loading Failed!! JID[%d] CHARID[%d]", m_dwJID,
                  m_dwCharID);
        break;
    case CHAR_DATA_LOAD_GUILD_CHEST:
        LogPrintf(0x1000000, "Guild Chest Data Loading Failed[JID: %d, CharID: %d, ShardID: %d]",
                  m_dwJID, m_dwCharID, m_dwShardID);
        break;
    default:
        BSAssertFail();
        break;
    }

    if (m_nTarget == CHAR_DATA_LOAD_CHAR)
    {
        if (!g_pLobby)
            BSAssertFail();
        g_pLobby->OnCharDataLoadingCompleted(this, FALSE);
    }
    else if (m_nTarget != CHAR_DATA_LOAD_MEMO)
    {
        CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
        if (pPC)
            pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    }
    return true;
}

void AQ_CharDataLoader::OnPost()
{
    if (m_nTarget != CHAR_DATA_LOAD_CHEST)
        return;
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
    else
        BSAssertFail();
}

void AQ_CharDataLoader::OnUnpost()
{
    if (m_nTarget != CHAR_DATA_LOAD_CHEST)
        return;
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (!pPC)
    {
        BSAssertFail();
        return;
    }
    if (GObj_Cast((CGObjChar*)pPC)->IsPC() != 1 || GObj_Cast(pPC)->GetJID() == m_dwJID)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}

BOOL CharData::LoadStorage(int nKind, DWORD dwStorageID)
{
    char szProc[LOAD_SQL_SIZE];
    char szSql[LOAD_SQL_SIZE];
    char szBindingSql[LOAD_SQL_SIZE];
    char szRentSql[LOAD_SQL_SIZE];

    InterlockedIncrement(&g_lQueryCount);
    std::string strNow;
    TIMESTAMP_STRUCT tsNow;
    GM_GetLocalTimestamp(&tsNow);
    GM_FormatTimestamp(&strNow, &tsNow);
    if (StringCchPrintfA(szProc, LOAD_SQL_SIZE,
                         "{?=CALL _DelExpiredRentItemInStorage (%d, %d,'%s')}", nKind,
                         dwStorageID, strNow.c_str()))
    {
        BSAssertFail();
        return FALSE;
    }

    __int64 nReturn = 0;
    int nResult = CDatabase::ExecDirectWithReturnValue(GetSingleton_CShardDB()->GetSession(), 1,
                                                       szProc, 3, &nReturn);
    if ((nResult & ~1) != 0 && nResult != SQL_NO_DATA)
    {
        BSAssertFail();
        LogPrintf(0x2000001,
                  "CALL _DelExpiredRentItemInStorage failed!! StorageType[%d],StorageID[%d]",
                  nKind, dwStorageID);
        return FALSE;
    }

    int nProcResult = (int)nReturn;
    if (nProcResult < 0)
    {
        const char* pszError;
        if (nProcResult == -3)
            pszError = "_DelExpiredRentItemInStorage::Item delete Failed! "
                       "StorageType[%d],StorageID[%d]";
        else if (nProcResult == -2)
            pszError = "_DelExpiredRentItemInStorage::Unknown Storage Type!! "
                       "StorageType[%d],StorageID[%d]";
        else if (nProcResult == -1)
            pszError = "_DelExpiredRentItemInStorage::Storage Update Failed!! "
                       "StorageType[%d],StorageID[%d]";
        else
            pszError = "_DelExpiredRentItemInStorage failed!! StorageType[%d],StorageID[%d]";
        BSAssertFail();
        LogPrintf(0x2000001, pszError, nKind, dwStorageID);
        return FALSE;
    }

    if ((unsigned int)nKind > CHAR_STORAGE_AVATAR || !s_aStorageLoad[nKind].pszSlot)
    {
        BSAssertFail();
        return FALSE;
    }
    const STORAGE_LOAD_DEF& def = s_aStorageLoad[nKind];

    CDBRecordList listSlot;
    CDBTable* pSlotTable = GetSingleton_CShardDB()->GetTable(def.nSlotTable);
    // The results of this format and of the slot select are not checked.
    StringCchPrintfA(szSql, LOAD_SQL_SIZE, def.pszSlot, dwStorageID);
    InterlockedIncrement(&g_lQueryCount);
    {
        std::string strQuery(szSql);
        pSlotTable->SelectCustom(strQuery, 1, &listSlot, 0);
    }
    if (!listSlot.size())
        return TRUE;

    InterlockedIncrement(&g_lQueryCount);
    SetItemSlots(nKind == CHAR_STORAGE_AVATAR, &listSlot);
    CDBObjectList_DetachAndClear(&listSlot, pSlotTable);
    CDBTable* pItemTable = GetSingleton_CShardDB()->GetTable(4);
    CDBTable* pBindingTable = GetSingleton_CShardDB()->GetTable(0x33);
    CDBTable* pRentTable = GetSingleton_CShardDB()->GetTable(0x34);
    if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, def.pszItem, dwStorageID) ||
        StringCchPrintfA(szBindingSql, LOAD_SQL_SIZE, def.pszBinding, dwStorageID) ||
        StringCchPrintfA(szRentSql, LOAD_SQL_SIZE, def.pszRent, dwStorageID))
    {
        BSAssertFail();
        return FALSE;
    }

    CDBRecordList* pItemList =
        nKind == CHAR_STORAGE_AVATAR ? &m_listAvatarItem : &m_listItem;
    if (!SelectIntoOrRelease(pItemTable, szSql, pItemList))
        return FALSE;
    if (!SelectIntoOrRelease(pBindingTable, szBindingSql, &m_listBindingOption))
        return FALSE;
    if (!SelectIntoOrRelease(pRentTable, szRentSql, &m_listRentItemInfo))
        return FALSE;
    return TRUE;
}

bool CharData::LoadTimedJobForPet(CDBRecordList* pList, DWORD dwCOSID, int nConn)
{
    char szClause[LOAD_SQL_SIZE];

    InterlockedIncrement(&g_lQueryCount);
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x12);
    if (StringCchPrintfA(szClause, LOAD_SQL_SIZE, "WHERE CharID = %d", dwCOSID))
    {
        LogPrintf(0x2000000,
                  "LOADTARGET_CHARDATA_N_INVENTORY_OF_LOADTIMEDJOB_FORPET  Failed (%d)", 1554);
        BSAssertFail();
        return false;
    }
    if (pTable->SelectWhere(szClause, nConn, pList, 0))
        return true;
    CDBObjectList_DetachAndClear(pList, pTable);
    LogPrintf(0x2000000, "LOADTARGET_CHARDATA_N_INVENTORY_OF_LOADTIMEDJOB_FORPET Failed (%d)",
              1562);
    return false;
}

BOOL DB_Select_INVENTORYFORLINKEDSTORAGE(__int64 nLinkedItemID, PCDATA_ITEM_ENTRY* pEntry)
{
    char szSql[LOAD_SQL_SIZE] = { 0 };
    CDBRecordList listSlot;

    CDBTable* pSlotTable = GetSingleton_CShardDB()->GetTable(0x30);
    // The results of this format and of the slot select are not checked.
    StringCchPrintfA(szSql, LOAD_SQL_SIZE,
                     "SELECT SLOT FROM _INVENTORYFORLINKEDSTORAGE WHERE LinkedItemID = %I64d AND "
                     "ItemID <> 0 AND ItemID IS NOT NULL ORDER BY SLOT ASC",
                     nLinkedItemID);
    InterlockedIncrement(&g_lQueryCount);
    std::string strQuery(szSql);
    pSlotTable->SelectCustom(strQuery, 1, &listSlot, 0);
    if (!listSlot.size())
        return TRUE;

    InterlockedIncrement(&g_lQueryCount);
    pEntry->SetSlots(&listSlot);
    CDBObjectList_DetachAndClear(&listSlot, pSlotTable);
    CDBTable* pItemTable = GetSingleton_CShardDB()->GetTable(4);
    if (StringCchPrintfA(szSql, LOAD_SQL_SIZE,
                         "SELECT IT.* FROM _INVENTORYFORLINKEDSTORAGE INV JOIN _ITEMS IT ON INV.It"
                         "emID=IT.ID64 \t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t   WHERE INV.LinkedItemID=%I6"
                         "4d AND INV.ItemID<>0 AND INV.ItemID IS NOT NULL ORDER BY INV.Slot ASC",
                         nLinkedItemID))
    {
        BSAssertFail();
        return FALSE;
    }
    return SelectIntoOrRelease(pItemTable, szSql, &pEntry->listItem) ? TRUE : FALSE;
}

BOOL DB_Select_CharCollectionBook(PCData* pData, DWORD dwCharID)
{
    char szSql[LOAD_SQL_SIZE];

    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x37);
    if (!pTable)
    {
        LogPrintf(0x2000000, "LOADTARGET INSTANCE_COLLECTION_BOOK fail (%d)", 2077);
        return FALSE;
    }
    // The result of this format is not checked.
    StringCchPrintfA(szSql, LOAD_SQL_SIZE, "SELECT * FROM _CharCollectionBook WHERE CharID = %d ",
                     dwCharID);
    std::string strQuery(szSql);
    if (pTable->SelectCustom(strQuery, 1, &pData->m_listCollectionBook, 0))
        return TRUE;
    LogPrintf(0x2000000, "LOADTARGET INSTANCE_COLLECTION_BOOK fail (%d)", 2086);
    return FALSE;
}

bool AQ_CharDataLoader::LoadCOS(CDBRecordList* pCOSList, BOOL bLoadInventory)
{
    char szClause[LOAD_SQL_SIZE];

    CDBTable* pCOSTable = GetSingleton_CShardDB()->GetTable(7);
    if (!pCOSTable)
    {
        BSAssertFail();
        return false;
    }

    CDBRecordList listCOS;
    if (pCOSList)
        listCOS = *pCOSList;

    // The COS of the summon items and the linked storage of the magic cubes.
    for (CDBRecordList::iterator it = m_Data.m_listItem.begin(); it != m_Data.m_listItem.end();
         ++it)
    {
        CInstanceItem* pItem = (CInstanceItem*)*it;
        pItem->ResolveRefObj();
        RefObjCommonRow* pRefObj = pItem->m_pRefObj;
        if (!pRefObj)
            BSAssertFail();

        if (RefTypeID_Is(pRefObj->TypeID, 0, 3, 2, 1) && pItem->Data)
        {
            if (StringCchPrintfA(szClause, LOAD_SQL_SIZE, "WHERE ID = %d", pItem->Data))
            {
                BSAssertFail();
                return false;
            }
            CDBRecordList listRow;
            InterlockedIncrement(&g_lQueryCount);
            if (!pCOSTable->SelectWhere(szClause, 1, &listRow, 0))
            {
                BSAssertFail();
                CDBObjectList_DetachAndClear(&listCOS, pCOSTable);
                CDBObjectList_DetachAndClear(&listRow, pCOSTable);
                return false;
            }
            if (listRow.size() != 1)
                BSAssertFail();
            if (!listRow.size())
            {
                CDBObjectList_DetachAndClear(&listCOS, pCOSTable);
                return false;
            }
            listCOS.push_back(listRow.front());
        }

        if (RefTypeID_Is(pRefObj->TypeID, 0, 3, 2, 3, 1))
        {
            PCDATA_ITEM_ENTRY entry;
            __int64 nID64 = pItem->ID64;
            if (pItem->Data == 0xFF)
            {
                if (!DB_Select_INVENTORYFORLINKEDSTORAGE(nID64, &entry))
                {
                    LogPrintf(0x2000000,
                              "LOADTARGET_CHARDATA_N_INVENTORY(MagicCubeStorage) Failed (%d)",
                              1656);
                    CDBObjectList_DetachAndClear(&listCOS, pCOSTable);
                    return false;
                }
                m_Data.m_mapItemEntry.insert(PCData::ItemEntryMap::value_type(nID64, entry));
            }
        }
    }

    // One CharData per COS.
    WORD wCount = (WORD)listCOS.size();
    if (wCount)
    {
        m_Data.m_vecCharData.resize(wCount);
        CDBRecordList::iterator it = listCOS.begin();
        for (WORD i = 0; i < wCount; ++i, ++it)
        {
            CInstanceCOS* pCOS = (CInstanceCOS*)*it;
            pCOS->ResolveRefObj();
            CharData& data = m_Data.m_vecCharData.at(i);
            data.m_pRecord = pCOS;
            if (bLoadInventory)
            {
                RefObjChar* pRefChar = (RefObjChar*)pCOS->m_pRefObj;
                if (!pRefChar)
                    BSAssertFail();
                if (pRefChar->InventorySize > 0 && (pCOS->State & 2) && (pCOS->State & 1) &&
                    !data.LoadStorage(CHAR_STORAGE_COS, pCOS->ID))
                {
                    // The entries of m_vecCharData let go of the COS records before they go back
                    // to their table (the original frees them twice).
                    BSAssertFail();
                    for (WORD j = 0; j <= i; ++j)
                        m_Data.m_vecCharData.at(j).m_pRecord = NULL;
                    CDBObjectList_DetachAndClear(&listCOS, pCOSTable);
                    LogPrintf(0x2000000, "LOADTARGET_CHARDATA_N_INVENTORY Failed (%d)", 1708);
                    return false;
                }
            }
            if (!CharData::LoadTimedJobForPet(&m_Data.m_vecCharData.at(i).m_listTimedJob, pCOS->ID, 1))
            {
                // As above.
                for (WORD j = 0; j <= i; ++j)
                    m_Data.m_vecCharData.at(j).m_pRecord = NULL;
                CDBObjectList_DetachAndClear(&listCOS, pCOSTable);
                LogPrintf(0x2000000, "LOADTARGET_CHARDATA_N_INVENTORY Failed (%d)", 1717);
                return false;
            }
        }
    }
    return true;
}

bool AQ_CharDataLoader::Execute()
{
    char szSql[LOAD_SQL_SIZE];

    if (!m_dwCharID)
        return false;
    if (m_nTarget == CHAR_DATA_LOAD_NONE)
        BSAssertFail();

    switch (m_nTarget)
    {
    case CHAR_DATA_LOAD_CHAR:
        {
            InterlockedIncrement(&g_lQueryCount);
            CDBRecordList listRow;
            const char* pszError = "LOADTARGET_CHARDATA_N_INVENTORY Failed (%d)";
            int nLine;
            CDBTable* pTable;

            // The character (slot 1).
            if (!GetSingleton_CShardDB()->GetTable(1)->SelectByKey(1, &listRow, 0, 1,
                                                                    m_dwCharID) ||
                !listRow.size())
            {
                LogPrintf(0x2000000, pszError, 679);
                return false;
            }
            m_Data.m_pRecord = TakeSingleRecord(listRow);

            // The inventory and the avatar inventory.
            if (!m_Data.LoadStorage(CHAR_STORAGE_INVENTORY, m_dwCharID))
            {
                LogPrintf(0x2000000, "LOADTARGET_CHARDATA_N_INVENTORY(PC Inventory) Failed (%d)",
                          693);
                return false;
            }
            if (!m_Data.LoadStorage(CHAR_STORAGE_AVATAR, m_dwCharID))
            {
                LogPrintf(0x2000000,
                          "LOADTARGET_CHARDATA_N_INVENTORY(Avatar Inventory) Failed (%d)", 702);
                return false;
            }

            // The COS of the character, then the COS of the summon items.
            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(7);
            if (!pTable)
            {
                BSAssertFail();
                LogPrintf(0x2000000, pszError, 736);
                return false;
            }
            // The result of this format is not checked.
            StringCchPrintfA(szSql, LOAD_SQL_SIZE,
                             "SELECT * FROM _CHARCOS WHERE OWNERCHARID = %d ORDER BY ID DESC",
                             m_dwCharID);
            {
                std::string strQuery(szSql);
                CDBRecordList listCOS;
                if (!pTable->SelectCustom(strQuery, 1, &listCOS, 0))
                {
                    CDBObjectList_DetachAndClear(&listCOS, pTable);
                    LogPrintf(0x2000000, pszError, 752);
                    return false;
                }
                if (!LoadCOS(&listCOS, TRUE))
                    return false;
            }

            // The skills (5), the masteries (6), the quests (0x0A) and the timed jobs (0x11):
            // the results of the selects are not checked.
            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(5);
            if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d", m_dwCharID))
            {
                nLine = 772;
                goto LFailAssert;
            }
            pTable->SelectWhere(szSql, 1, &m_Data.m_listSkill, 0);

            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(6);
            if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d", m_dwCharID))
            {
                nLine = 782;
                goto LFailAssert;
            }
            pTable->SelectWhere(szSql, 1, &m_Data.m_listSkillMastery, 0);

            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(0x0A);
            if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d", m_dwCharID))
            {
                nLine = 795;
                goto LFailAssert;
            }
            pTable->SelectWhere(szSql, 1, &m_Data.m_listQuest, 0);

            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(0x11);
            if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d OR JID = %d",
                                 m_dwCharID, m_dwJID))
            {
                nLine = 834;
                goto LFailAssert;
            }
            pTable->SelectWhere(szSql, 1, &m_Data.m_listTimedJob, 0);

            // The static avatar (0x13) must not be empty.
            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(0x13);
            if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d", m_dwCharID))
            {
                nLine = 848;
                goto LFailAssert;
            }
            if (!pTable->SelectWhere(szSql, 1, &m_Data.m_listStaticAvatar, 0) ||
                !m_Data.m_listStaticAvatar.size())
            {
                LogPrintf(0x2000000, "LOADTARGET_STATICAVARTARS Failed (CharID:%d)", m_dwCharID);
                return false;
            }

            // The game world data (0x1A).
            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(0x1A);
            if (!pTable ||
                StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d", m_dwCharID))
            {
                nLine = 866;
                goto LFailAssert;
            }
            pTable->SelectWhere(szSql, 1, &m_Data.m_listGameWorldData, 0);

            // The trijob record (0x1F).
            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(0x1F);
            if (!pTable ||
                StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d", m_dwCharID))
            {
                nLine = 881;
                goto LFailAssert;
            }
            if (!pTable->SelectWhere(szSql, 1, &listRow, 0) || !listRow.size())
            {
                LogPrintf(0x2000000, pszError, 889);
                return false;
            }
            m_Data.m_pTrijob = TakeSingleRecord(listRow);

            // The client configuration (0x21) and the blocked whisperers (0x24).
            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(0x21);
            if (!pTable || StringCchPrintfA(szSql, LOAD_SQL_SIZE,
                                            "WHERE CharID = %d ORDER BY ConfigType, SlotSeq",
                                            m_dwCharID))
            {
                nLine = 906;
                goto LFailAssert;
            }
            pTable->SelectWhere(szSql, 1, &m_Data.m_listClientConfig, 0);

            InterlockedIncrement(&g_lQueryCount);
            pTable = GetSingleton_CShardDB()->GetTable(0x24);
            if (!pTable ||
                StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE OwnerID = %d", m_dwCharID))
            {
                nLine = 945;
                goto LFailAssert;
            }
            pTable->SelectWhere(szSql, 1, &m_listBlocked, 0);

            // The safe trade record (0x31) of a trijob record whose BYTE +0x1C is 1.
            if (m_Data.m_pTrijob && ((const CInstanceCharTrijob*)m_Data.m_pTrijob)->JobType == 1)
            {
                pszError = "LOADTARGET_CHARDATA_N_INVENTORY Failed SafeTrade (%d)";
                InterlockedIncrement(&g_lQueryCount);
                pTable = GetSingleton_CShardDB()->GetTable(0x31);
                if (!pTable ||
                    StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d", m_dwCharID))
                {
                    nLine = 978;
                    goto LFailAssert;
                }
                if (!pTable->SelectWhere(szSql, 1, &listRow, 0) || !listRow.size())
                {
                    nLine = 986;
                    goto LFailAssert;
                }
                m_Data.m_pSafeTrade = TakeSingleRecord(listRow);
            }
            else
            {
                m_Data.m_pSafeTrade = NULL;
            }

            // The chest information of the account (0x2F by JID).
            InterlockedIncrement(&g_lQueryCount);
            if (!GetSingleton_CShardDB()->GetTable(0x2F)->SelectByKey(1, &listRow, 0, 1,
                                                                       m_dwJID) ||
                !listRow.size())
            {
                LogPrintf(0x2000000, "LOADTARGET_CHEST Failed (%d)", 1012);
                LogPrintf(0x2000000, "failed to load user's chest size [UserJID: %d]", m_dwJID);
                return false;
            }
            m_Data.m_pChestInfo = TakeSingleRecord(listRow);

            // The result of the collection book load is not checked.
            DB_Select_CharCollectionBook(&m_Data, m_dwCharID);
            return true;

        LFailAssert:
            LogPrintf(0x2000000, pszError, nLine);
            BSAssertFail();
            return false;
        }

    case CHAR_DATA_LOAD_CHEST:
        {
            InterlockedIncrement(&g_lQueryCount);
            __int64 nGold = 0;
            if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, "{CALL _GET_USER_GOLD (%d, ?)}", m_dwJID))
                break;
            int nResult = CDatabase::ExecDirectWithReturnValue(
                GetSingleton_CShardDB()->GetSession(), 1, szSql, 5, &nGold);
            if ((nResult & ~1) != 0)
            {
                LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, szSql);
                return false;
            }
            m_Data.m_dwGoldLow = (DWORD)nGold;
            m_Data.m_dwGoldHigh = (DWORD)(nGold >> 32);
            if (!m_Data.LoadStorage(CHAR_STORAGE_CHEST, m_dwJID))
                return false;
            return LoadCOS(NULL, FALSE);
        }

    case CHAR_DATA_LOAD_COS:
        BSAssertFail();
        return true;

    case CHAR_DATA_LOAD_MEMO:
        {
            if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, "WHERE CharID = %d", m_dwCharID))
                break;
            CDBTable* pTable = GetSingleton_CShardDB()->GetTable(0x15);
            if (!pTable)
                break;
            MemoList_Release(&m_listMemo);
            InterlockedIncrement(&g_lQueryCount);
            if (pTable->SelectWhere(szSql, 1, &m_listMemo, 0))
                return true;
            CDBObjectList_DetachAndClear(&m_listMemo, pTable);
            break;
        }

    case CHAR_DATA_LOAD_GUILD_CHEST:
        {
            InterlockedIncrement(&g_lQueryCount);
            CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
            if (!pPC)
                return false;
            DWORD dwGuildID = pPC->GetGuildID();
            __int64 nGold = 0;
            if (StringCchPrintfA(szSql, LOAD_SQL_SIZE, "{CALL _GET_GUILD_GOLD (%d, ?)}",
                                 dwGuildID))
                break;
            int nResult = CDatabase::ExecDirectWithReturnValue(
                GetSingleton_CShardDB()->GetSession(), 1, szSql, 5, &nGold);
            if ((nResult & ~1) != 0)
            {
                LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, szSql);
                return false;
            }
            m_Data.m_dwGoldLow = (DWORD)nGold;
            m_Data.m_dwGoldHigh = (DWORD)(nGold >> 32);
            if (!m_Data.LoadStorage(CHAR_STORAGE_GUILD_CHEST, dwGuildID))
                return false;
            return LoadCOS(NULL, FALSE);
        }

    default:
        BSAssertFail();
        LogPrintf(0x2000001, "Unknow CharData Load target!! TARGET[%d]", m_nTarget);
        return false;
    }

    // The format, table and select failures of the chest, memo and guild chest loads.
    BSAssertFail();
    return false;
}

// ---------------------------------------------------------------------------------------------
// AQ_CharDataSaver

AQ_CharDataSaver::AQ_CharDataSaver()
{
    m_nType = AQ_TYPE_CHAR_DATA_SAVER;
}

AQ_CharDataSaver::~AQ_CharDataSaver()
{
    AQ_CharDataSaver::ReleaseId();
}
