#include "SR_GameServer/AsyncQuery_Storage.h"

#include "BSLib/DB/DBQuery.h"
#include "BSLib/DB/Database.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerFramework/Trigger.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjExtern.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GameWorldExtern.h"

#include <strsafe.h>

#include "SR_GameServer/AsyncQuery_LogWriter.h"
#include "SR_GameServer/AsyncQuery_OpenMarket.h"
#include <math.h>
#include <stdlib.h>
#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "BSLib/Util/TimeSpan.h"           // CDateTime
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/FleaMarket.h"
#include "SR_GameServer/FMarketManager.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GItemEquip.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/OpenMarketAgent.h"
#include "SR_GameServer/OpenMarketMgr.h"
#include "SR_GameServer/TradeMgr.h"
#include "SR_GameServer/GItemStorage.h"
#include "SR_GameServer/Guild.h"

using ServerFramework::CClassTrigger;

namespace
{

enum { STORAGE_SQL_SIZE = 0xC00 };

const char* const SLOT_INIT_FAILED = "AQ_SlotUpdater::Init() Failed! - Line: %d";

const char* const PACKAGE_INIT_FAILED =
    "AQ_StorageUpdaterForPacakageItem::Init() Failed!! - Line: %d";

const char* const PACKAGE_DOWORK_FAILED =
    "AQ_StorageUpdaterForPacakageItem::DoWork() Failed!! - Line: %d";

inline DWORD GObj_GetObjectID(void* pObj)
{
    return ((const CGObjPC*)pObj)->m_dwGameID;
}

// The CDBQuery of the August 2011 framework is 0x2828 bytes: +0x2824 is a "no row yet" flag
// the row trigger clears on the first row.
struct PackageItemQuery : public CDBQuery
{
    DWORD   m_bNoRow;       // +2824
};

C_ASSERT(sizeof(PackageItemQuery) == 0x2828);

// The source file the stored procedure errors name.
const char* const STORAGE_SOURCE_FILE =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\AsyncQuery_Storage.cpp";

// The three spellings of the Init failure log.
const char* const INIT_FAILED       = "AQ_StorageUpdater::Init() Failed - Line: %d";

const char* const INIT_FAILED_1     = "AQ_StorageUpdater::Init() Failed! - Line: %d";

const char* const INIT_FAILED_2     = "AQ_StorageUpdater::Init() Failed!! - Line: %d";

const char* const DOWORK_FAILED     = "AQ_StorageUpdater::DoWork() Failed!! - Line: %d";

// The OptLevel check of sub_45A9A0 / sub_45BB60: an OptLevel above 250 is logged, asserted
// and set to 250 through the column setter.
void CheckOptLevel(CGItem* pItem, CGObjPC* pPC)
{
    CInstanceItem* pRecord = pItem->GetRecord();
    if (pRecord->OptLevel <= 0xFA)
        return;
    BYTE byOptLevel = pRecord->OptLevel;
    DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
    LogPrintf(0x2000000, "Invalid Item!!! - Owner: %s, RefID: %d, OptLevel: %d",
              GObj_Cast(pPC)->GetCharName(), dwRefID, byOptLevel);
    BSAssertFail();
    pItem->GetRecord()->SetColumn(&InstanceItemData::OptLevel, (BYTE)0xFA);
}

// The log of an item that already has a database ID (the order of the calls is the original's).
void LogAddItemFailure(CGItem* pItem, BYTE bySlot)
{
    const char* pszCreater = pItem->GetRecord()->CreaterName.c_str();
    WORD wCount = (WORD)pItem->GetStockCount();
    const char* pszName = GObj_Cast((CGObj*)pItem)->GetCodeName();
    LogPrintf(0x2000000,
              "BuildQuery_AddItem():: TargetSlot: %d, ItemName: %s, stock_count: %d, "
              "CreaterName: %s",
              bySlot, pszName, wCount, pszCreater);
}

// The twelve magic parameters of a statement: "%s,<value>" for the used ones, "%s,0" for the
// rest, written into szParams (which is also the %s argument), then the closing format.
BOOL AppendMagParams(char* pszSql, BYTE byCount, const __int64* pnParams,
                     const char* pszClose, const __int64* pnLast)
{
    char szParams[STORAGE_SQL_SIZE];
    szParams[0] = 0;
    for (int i = 0; i < 12; ++i)
    {
        HRESULT hr;
        if (i < byCount)
            hr = StringCchPrintfA(szParams, STORAGE_SQL_SIZE, "%s,%I64d", szParams, pnParams[i]);
        else
            hr = StringCchPrintfA(szParams, STORAGE_SQL_SIZE, "%s,0", szParams);
        if (hr)
        {
            BSAssertFail();
            return FALSE;
        }
    }
    HRESULT hr;
    if (pnLast)
        hr = StringCchPrintfA(szParams, STORAGE_SQL_SIZE, pszClose, szParams, *pnLast);
    else
        hr = StringCchPrintfA(szParams, STORAGE_SQL_SIZE, pszClose, szParams);
    if (hr || StringCchCatA(pszSql, STORAGE_SQL_SIZE, szParams))
    {
        BSAssertFail();
        return FALSE;
    }
    return TRUE;
}

// The two parameters of a _Bind_Option_Manager call of the storage jobs: the return value (int
// output) and the slot of the option (TINYINT input / output, the value sign-extended).
void PushBindOptionParams(DBParamList* pParams, CInstanceBindingOptionWithItem* pOption)
{
    DB_PARAM param;
    memset(&param, 0, sizeof(param));
    param.nType = DBPARAM_INTEGER;
    param.nIOType = SQL_PARAM_OUTPUT;
    pParams->push_back(param);
    param.llValue = (int)pOption->nSlot;
    param.nType = DBPARAM_TINYINT;
    param.nIOType = SQL_PARAM_INPUT_OUTPUT;
    pParams->push_back(param);
}

}  // namespace

// The alchemy stone tests of the add statements (RefTypeID_Is_3_3_11_2 / _1, == 1 each).
BOOL CGItem::IsAlchemyStone()
{
    WORD wTypeID;
    if (InstanceItem_IsTypeID(*GetTID(&wTypeID), 3, 11, 2) == 1)
        return TRUE;
    return InstanceItem_IsTypeID(*GetTID(&wTypeID), 3, 11, 1) == 1;
}

// The item test of operations 39 .. 41 (sub_44A930, item 3-2-3-1).
BOOL CGItem::IsLinkedStorageItem()
{
    WORD wTypeID;
    return InstanceItem_IsTypeID(*GetTID(&wTypeID), 2, 3, 1);
}

// CGObj slot 225 on an item: its dirty group 2 is cleared.
void CGItem::ClearRecordDirty(unsigned int nGroup)
{
    ((CGObjPC*)this)->ClearRecordDirty(nGroup);
}

// The storage of the kind (GOBJ_STORAGE_*; the binary adds the kind to the object as an
// offset). A pet has only the inventory.
CGStorage* CGObjPC::GetStorage(DWORD dwKind)
{
    switch (dwKind)
    {
    case GOBJ_STORAGE_INVENTORY:
        return &m_Inventory;
    case GOBJ_STORAGE_AVATAR:
        return &m_AvatarInventory;
    case GOBJ_STORAGE_CHEST:
        return &m_Chest;
    case GOBJ_STORAGE_GUILD_CHEST:
        return &m_GuildChest;
    }
    BSAssertFail();
    return NULL;
}

AQ_JOB_POOL(AQ_StorageUpdater);

// ---------------------------------------------------------------------------------------------
// Shared with AQ_StorageUpdaterForPacakageItem

HRESULT AQ_FormatRentInfo(char* pszSql, CGItem* pItem)
{
    CInstanceItem* pRecord = pItem->GetRecord();
    TIMESTAMP_STRUCT tFirst;
    TIMESTAMP_STRUCT tSecond;
    TIMESTAMP_STRUCT tMeterRate;
    pRecord->GetRentPeriod(&tFirst, &tSecond);
    __int64 nItemDBID = pRecord->GetRentItemDBID();
    int nRentType = pRecord->GetRentType();
    pRecord->GetRentMeterRateTime(&tMeterRate);
    WORD wCanDelete = pRecord->GetRentCanDelete();
    WORD wCanRecharge = pRecord->GetRentCanRecharge();
    WORD wPackingState;
    int nPackingTime;
    pRecord->GetRentPacking((short*)&wPackingState, &nPackingTime);
    memset(pszSql, 0, STORAGE_SQL_SIZE);
    return StringCchPrintfA(pszSql, STORAGE_SQL_SIZE,
                            "{?=CALL _Rent_Info_Manager (%d, %I64d, %d, %d, %d, "
                            "'%d-%d-%d %d:%d:%d', '%d-%d-%d %d:%d:%d', '%d-%d-%d %d:%d:%d', "
                            "%d, %d )}",
                            0, nItemDBID, nRentType, wCanDelete, wCanRecharge,
                            tFirst.year, tFirst.month, tFirst.day, tFirst.hour, tFirst.minute,
                            tFirst.second,
                            tSecond.year, tSecond.month, tSecond.day, tSecond.hour,
                            tSecond.minute, tSecond.second,
                            tMeterRate.year, tMeterRate.month, tMeterRate.day, tMeterRate.hour,
                            tMeterRate.minute, tMeterRate.second,
                            wPackingState, nPackingTime);
}

bool AQ_ExecRentInfo(const std::string& strQuery, const char* pszFunction, int nLine)
{
    DBParamList params;
    DB_PARAM param;
    memset(&param, 0, sizeof(param));
    param.nType = DBPARAM_INTEGER;
    param.nIOType = SQL_PARAM_OUTPUT;
    params.push_back(param);
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithParams(g_pShardDB->GetSession(), 0, strQuery.c_str(),
                                                  &params);
    if (nResult & ~1)
    {
        LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, strQuery.c_str());
        return false;
    }
    if (params.front().nValue < 0)
    {
        LogPrintf(0x1000000, "## Stored procedure Error(%d): %s ## %s %s %d",
                  params.front().nValue, strQuery.c_str(), STORAGE_SOURCE_FILE, pszFunction,
                  nLine);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// AQ_StorageUpdater

AQ_StorageUpdater::AQ_StorageUpdater()
{
    m_dwJID = 0;
    m_dwOwnerID = 0;
    m_nResult = 0;
    m_dw1D4 = 0;
    m_nType = 1;
}

AQ_StorageUpdater::~AQ_StorageUpdater()
{
    AQ_StorageUpdater::ReleaseId();
}

AQ_JOB_POOL(AQ_SlotUpdater);

AQ_JOB_POOL(AQ_StorageExpander);

AQ_JOB_POOL(AQ_StorageUpdaterForPacakageItem);

AQ_JOB_POOL(AQ_StorageUpdaterForCashPacakageItem);

// ---------------------------------------------------------------------------------------------
// AQ_SlotUpdater

AQ_SlotUpdater::AQ_SlotUpdater()
{
    m_nType = 8;
    m_dwJID = 0;
    m_dwOwnerID = 0;
}

const char* CGItem::GetCreaterName()
{
    return GetRecord()->CreaterName.c_str();
}

BYTE CGItem::GetOptLevel(BOOL bTotal, BYTE byExtra)
{
    if (!bTotal)
        return GetRecord()->OptLevel;
    BYTE byOptLevel = GetRecord()->OptLevel;
    BYTE byLevel = (BYTE)(SumBindingOptionValues2() + byOptLevel + byExtra);
    // The original passes the slot of byExtra for the high WORD (it is not read again).
    WORD wHigh = 0;
    DWORD dwOut = 0;
    WORD wID = 0;
    mfunc_desc* pDesc = NULL;
    if (FindMagParam(0x7265696E, &wHigh, &dwOut, &pDesc, &wID) == -1)
        return byLevel;
    return (BYTE)(byLevel + static_cast<const mfunc_single_value*>(pDesc)->m_dwValue);
}

BYTE CGItem::SumBindingOptionValues2()
{
    BYTE bySum = 0;
    CInstanceItem::BindingOptionList* pList = FindBindingOptions(2);
    if (pList)
    {
        for (CInstanceItem::BindingOptionList::iterator it = pList->begin();
             it != pList->end(); ++it)
        {
            if (*it)
                bySum = (BYTE)(bySum + (*it)->nOptValue);
        }
    }
    return bySum;
}

BYTE CGItem::GetMagParamNum()
{
    BYTE byNum = GetRecord()->MagParamNum;
    if (byNum > 12)
    {
        LogPrintf(0x2000001, "Item's MagParamNum(%d) is out of range", byNum);
        BSAssertFail();
    }
    return byNum;
}

BOOL CGItem::HasID64()
{
    return GetRecord()->ID64 != 0;
}

int CGItem::GetMaxStack()
{
    CInstanceItem* pRecord = GetRecord();
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    return static_cast<RefObjItem*>(pRecord->m_pRefObj)->MaxStack;
}

void AQ_StorageUpdater::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_Update.Reset();
    m_listQuery.clear();
    m_str1B4.clear();
    m_listBindQuery.clear();
    m_listOption.clear();
    m_listRentQuery.clear();
    m_dwJID = 0;
    m_dwOwnerID = 0;
    m_pItem = NULL;
    m_dw1D4 = 0;
    m_n1A0 = 0;
    m_nResult = 0;
}

void AQ_StorageUpdater::OnPost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_StorageUpdater::OnUnpost()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC && GObj_Cast((CGObjChar*)pPC)->IsPC() && GObj_Cast(pPC)->GetJID() == m_dwJID)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}

void AQ_StorageUpdater::SetPlayer(CGObjPC* pPC)
{
    bool bSame = m_Update.m_pPC2 == pPC;
    m_Update.m_pPC = pPC;
    CGObjPC* pOwner = pPC;
    if (!bSame)
        pOwner = (CGObjPC*)(CGObjChar*)pPC->m_COSManager.FindCOS(m_dwOwnerID);
    m_Update.m_pPC2 = pOwner;
}

BOOL AQ_StorageUpdater::HasItemResult() const
{
    switch (m_Update.m_byOperation)
    {
    case 0:
    case 1:
    case 16:
        return m_Update.m_byMoveType == 2;
    case 6:
    case 8:
    case 14:
    case 17:
    case 19:
    case 21:
    case 24:
    case 28:
    case 34:
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL AQ_StorageUpdater::NeedsBindingOptions() const
{
    switch (m_Update.m_byOperation)
    {
    case 6:
    case 17:
    case 28:
    case 34:
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL AQ_StorageUpdater::NeedsRentInfo() const
{
    switch (m_Update.m_byOperation)
    {
    case 0:
        return m_Update.m_byMoveType == 2;
    case 6:
    case 14:
    case 17:
    case 21:
    case 28:
        return TRUE;
    default:
        return FALSE;
    }
}

BOOL AQ_StorageUpdater::Init(STORAGE_UPDATE* pUpdate)
{
    char szSql[STORAGE_SQL_SIZE];

    InitOwner();
    if (m_nResult)
        BSAssertFail();
    m_listQuery.clear();
    m_str1B4.clear();
    m_pItem = NULL;
    m_nResult = 0;
    m_dw1D4 = 0;
    m_Update = *pUpdate;
    CGObjPC* pPC = m_Update.m_pPC;
    CGObjPC* pOwner = m_Update.m_pPC2;
    if (!pPC || !pOwner)
    {
        LogPrintf(0x2000000, INIT_FAILED_2, 85);
        BSAssertFail();
        return FALSE;
    }
    BYTE byOperation = m_Update.m_byOperation;
    if ((byOperation == 16 || byOperation == 17 || byOperation == 18 || byOperation == 19 ||
         byOperation == 20) && !GObj_Cast((CGObjChar*)pOwner)->IsCOS())
    {
        LogPrintf(0x2000000, INIT_FAILED_2, 92);
        BSAssertFail();
        return FALSE;
    }
    // Only the low DWORD of slot 224 is tested.
    DWORD dwCharID = pOwner->GetCharID();
    if (!dwCharID)
    {
        LogPrintf(0x2000000, INIT_FAILED_2, 100);
        BSAssertFail();
        return FALSE;
    }
    m_dwCharID = dwCharID;
    m_dwJID = GObj_Cast(pPC)->GetJID();
    m_dwOwnerID = GObj_GetObjectID(pOwner);
    CGame::FindPCByJID(m_dwJID);
    CGame::FindObjectByID(m_dwOwnerID);
    DWORD dwJID = GObj_Cast(pPC)->GetJID();

    BOOL bResult;
    switch (m_Update.m_byOperation)
    {
    case 0:
    case 16:
        {
            CGStorage* pStorage = pOwner->GetStorage(GOBJ_STORAGE_INVENTORY);
            bResult = BuildMoveInStorage(&m_Update, pStorage, dwJID, dwCharID);
            if (!bResult)
                return FALSE;
            for (UINT i = 0; i < m_Update.m_vecSub.size(); ++i)
            {
                bResult = BuildMoveInStorage(&m_Update.m_vecSub.at(i), pStorage, dwJID, dwCharID);
                if (!bResult)
                    return FALSE;
            }
        }
        break;
    case 1:
        if (GObj_Cast((CGObjChar*)pPC)->IsPC() != 1)
            BSAssertFail();
        bResult = BuildMoveInStorage(&m_Update, pPC->GetStorage(GOBJ_STORAGE_CHEST), dwJID,
                                     dwCharID);
        break;
    case 29:
        if (GObj_Cast((CGObjChar*)pPC)->IsPC() != 1)
            BSAssertFail();
        bResult = BuildMoveInStorage(&m_Update, pPC->GetStorage(GOBJ_STORAGE_GUILD_CHEST),
                                     dwJID, dwCharID);
        break;
    case 6:
    case 14:
    case 17:
    case 21:
    case 28:
        bResult = BuildAddItem(dwCharID, pPC, pOwner->GetStorage(GOBJ_STORAGE_INVENTORY));
        break;
    case 7:
    case 15:
    case 18:
    case 22:
        bResult = BuildDeleteItem(pPC, pOwner->GetStorage(GOBJ_STORAGE_INVENTORY),
                                  (__int64)dwCharID);
        break;
    case 8:
    case 19:
        bResult = BuildAddItem(dwCharID, pPC, pOwner->GetStorage(GOBJ_STORAGE_INVENTORY));
        if (bResult == 1)
            pPC->ClearRecordDirty(3);
        break;
    case 9:
    case 20:
        bResult = BuildDeleteItem(pPC, pOwner->GetStorage(GOBJ_STORAGE_INVENTORY),
                                  (__int64)dwCharID);
        if (bResult == 1)
            pPC->ClearRecordDirty(3);
        break;
    case 24:
        bResult = BuildBuyCashItem(pPC);
        break;
    case 34:
        bResult = BuildRestoreSoldItem(pPC, pOwner->GetStorage(GOBJ_STORAGE_INVENTORY),
                                       dwCharID);
        if (bResult == 1)
            pPC->ClearRecordDirty(3);
        break;
    case 35:
    case 36:
        if (GObj_Cast((CGObjChar*)pPC)->IsPC() != 1)
            BSAssertFail();
        // fall through
    case 2:
    case 3:
    case 10:
    case 11:
    case 12:
    case 30:
    case 31:
    case 32:
    case 33:
        bResult = BuildChestMove(pPC);
        break;
    case 39:
    case 40:
        {
            // The update of the caller gives the slot and the moves (the copy is the same).
            CGStorage* pInventory = pOwner->GetStorage(GOBJ_STORAGE_INVENTORY);
            BYTE bySlot = m_Update.m_byOperation == 39 ? pUpdate->m_bySlot : pUpdate->m_bySrcSlot;
            CGItem* pItem = pInventory->GetItem(bySlot);
            if (!pItem || !pItem->IsLinkedStorageItem())
                return FALSE;
            CGStorage* pLinked = pItem->GetLinkedStorage();
            if (!pLinked)
                return FALSE;
            STORAGE_UPDATE::SubVector& vecSub = pUpdate->m_vecSub;
            if (vecSub.size() == 0)
                return FALSE;
            for (UINT i = 0; i < vecSub.size(); ++i)
            {
                __int64 nItemID = GObj_Cast(pItem)->GetID64();
                if (m_Update.m_byOperation == 39)
                    bResult = BuildMoveBetweenStorages(&vecSub.at(i), pInventory, pLinked, nItemID);
                else
                    bResult = BuildMoveBetweenStorages(&vecSub.at(i), pLinked, pInventory, nItemID);
                if (!bResult)
                    return FALSE;
            }
        }
        break;
    case 41:
        {
            CGItem* pItem = (pOwner->GetStorage(GOBJ_STORAGE_INVENTORY))->GetItem((int)m_Update.m_adwParam[2]);
            if (!pItem || !pItem->IsLinkedStorageItem())
                return FALSE;
            __int64 nItemID = GObj_Cast(pItem)->GetID64();
            bResult = BuildDeleteItem(pPC, pItem->GetLinkedStorage(), nItemID);
        }
        break;
    case 42:
        {
            m_pItem = (pPC->GetStorage(GOBJ_STORAGE_INVENTORY))->GetItem(m_Update.m_bySlot);
            if (!m_pItem)
                return FALSE;
            WORD wTypeID;
            if (!InstanceItem_IsTypeID(*GObj_Cast(m_pItem)->GetTID(&wTypeID), 2, 3))
                return FALSE;
            if (m_pItem->GetRecord()->Data != 0)
                return FALSE;
            memset(szSql, 0, sizeof(szSql));
            if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                 "{CALL _STRG_ADD_LINKED_STORAGE (?, %d, %d )}",
                                 pPC->GetCharID(), m_Update.m_bySlot))
            {
                BSAssertFail();
                return FALSE;
            }
            m_listQuery.push_back(std::string(szSql));
            bResult = TRUE;
        }
        break;
    default:
        BSAssertFail();
        LogPrintf(0x2000000, INIT_FAILED_2, 317);
        return FALSE;
    }
    if (!bResult)
        return FALSE;
    if (m_listQuery.size() == 0)
        BSAssertFail();
    return TRUE;
}

BOOL AQ_StorageUpdater::BuildMoveInStorage(STORAGE_UPDATE* pSub, CGStorage* pStorage,
                                           DWORD dwJID, DWORD dwCharID)
{
    char szSql[STORAGE_SQL_SIZE];
    int nLine;

    if (!dwJID || !dwCharID)
    {
        nLine = 896;
        goto LogFailure;
    }
    {
        CGItem* pFrom = pStorage->GetItem(pSub->m_bySrcSlot);
        CGItem* pTo = pStorage->GetItem(pSub->m_bySlot);
        int nFromData = pFrom ? pFrom->GetRecord()->Data : 0;
        int nToData = pTo ? pTo->GetRecord()->Data : 0;
        if (pFrom)
            pFrom->ClearRecordDirty(2);
        if (pTo)
            pTo->ClearRecordDirty(2);
        CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
        if (!pPC)
            BSAssertFail();
        HRESULT hr;
        switch (pSub->m_byMoveType)
        {
        case 0:
        case 4:
            {
                if (!pTo)
                    return FALSE;
                int bFlag = pSub->m_byMoveType == 4;
                if (bFlag == 1 && pStorage->GetTypeDword())
                    BSAssertFail();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{?=CALL _STRG_MOVE_ITEM (%d,%d,%d,%d,%d,%d,%d,%d)}",
                                      pSub->m_byOperation, dwJID, dwCharID, pPC->GetGuildID(),
                                      pSub->m_bySrcSlot, pSub->m_bySlot, nToData, bFlag);
            }
            break;
        case 1:
            if (!pTo || !nToData)
            {
                nLine = 953;
                goto LogFailure;
            }
            if (!GObj_Cast(pTo)->IsExpendables())
            {
                nLine = 960;
                goto LogFailure;
            }
            hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                  "{?=CALL _STRG_MERGE_ITEM (%d, %d,%d,%d, %d,%d, %d,%d)}",
                                  pSub->m_byOperation, dwJID, dwCharID, pPC->GetGuildID(),
                                  pSub->m_bySrcSlot, pSub->m_bySlot, nFromData, nToData);
            break;
        case 2:
            if (!pFrom || !pTo)
            {
                nLine = 980;
                goto LogFailure;
            }
            if (!GObj_Cast(pFrom)->IsExpendables() || !GObj_Cast(pTo)->IsExpendables())
            {
                nLine = 987;
                goto LogFailure;
            }
            if (GObj_Cast(pFrom)->IsSpecialty() || GObj_Cast(pTo)->IsSpecialty())
            {
                LogPrintf(0x2000000,
                          "AQ_StorageUpdater::Init() Failed! - Line: %d, Special Item can't "
                          "split!!",
                          995);
                BSAssertFail();
                return FALSE;
            }
            if (!nFromData || !nToData)
            {
                nLine = 1002;
                goto LogFailure;
            }
            if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                 "{CALL _STRG_SPLIT_ITEM (?, ?, %d, %d,%d, %d,%d, %d,%d)}",
                                 pSub->m_byOperation, dwJID, dwCharID, pSub->m_bySrcSlot,
                                 pSub->m_bySlot, nFromData, nToData))
            {
                BSAssertFail();
                return FALSE;
            }
            m_pItem = pTo;
            m_nSerial = 0;
            hr = S_OK;
            break;
        case 3:
            if (!pFrom || !pTo)
            {
                nLine = 1025;
                goto LogFailure;
            }
            // The target slot comes before the source slot here.
            hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                  "{?=CALL _STRG_SWAP_ITEM (%d, %d,%d,%d, %d,%d, %d,%d)}",
                                  pSub->m_byOperation, dwJID, dwCharID, pPC->GetGuildID(),
                                  pSub->m_bySlot, pSub->m_bySrcSlot, nFromData, nToData);
            break;
        default:
            nLine = 1041;
            goto LogFailure;
        }
        if (hr)
        {
            BSAssertFail();
            return FALSE;
        }
        m_listQuery.push_back(std::string(szSql));
        return m_listQuery.size() != 0;
    }

LogFailure:
    LogPrintf(0x2000000, INIT_FAILED_1, nLine);
    BSAssertFail();
    return FALSE;
}

BOOL AQ_StorageUpdater::BuildMoveBetweenStorages(STORAGE_UPDATE* pSub, CGStorage* pFrom,
                                                 CGStorage* pTo, __int64 nItemID)
{
    char szSql[STORAGE_SQL_SIZE];

    CGObjPC* pPC = pSub->m_pPC;
    DWORD dwJID = GObj_Cast(pPC)->GetJID();
    DWORD dwCharID = pPC->GetCharID();
    if (!dwJID || !dwCharID)
    {
        LogPrintf(0x2000000, INIT_FAILED, 1466);
        BSAssertFail();
        return FALSE;
    }
    CGItem* pFromItem = pFrom->GetItem(pSub->m_bySrcSlot);
    CGItem* pToItem = pTo->GetItem(pSub->m_bySlot);
    int nToData = pToItem ? pToItem->GetRecord()->Data : 0;
    if (pFromItem)
        pFromItem->ClearRecordDirty(2);
    if (pToItem)
        pToItem->ClearRecordDirty(2);
    if (pSub->m_byMoveType)
    {
        LogPrintf(0x2000000, INIT_FAILED_1, 1575);
        BSAssertFail();
        return FALSE;
    }
    if (!pToItem)
        return FALSE;
    if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                         "{?=CALL _STRG_MOVE_ITEM (%d,%d,%d,%I64d,%d,%d,%d,%d)}",
                         pSub->m_byOperation, dwJID, dwCharID, nItemID, pSub->m_bySrcSlot,
                         pSub->m_bySlot, nToData, 0))
    {
        BSAssertFail();
        return FALSE;
    }
    m_listQuery.push_back(std::string(szSql));
    return m_listQuery.size() != 0;
}

BOOL AQ_StorageUpdater::BuildDeleteItem(CGObjPC* pPC, CGStorage* pStorage, __int64 nOwnerID)
{
    char szSql[STORAGE_SQL_SIZE];
    int nLine;

    BYTE bySlot = m_Update.m_bySrcSlot;
    if (bySlot == 0xFF)
        nLine = 406;
    else if (!nOwnerID)
        nLine = 417;
    else if (pStorage->GetItem(bySlot))
        nLine = 427;
    else
    {
        m_nSerial = m_Update.m_nItemSerial;
        if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                             "{?=CALL _STRG_DEL_ITEM (%d, %I64d,%d, %I64d)}",
                             m_Update.m_byOperation, nOwnerID, m_Update.m_bySrcSlot,
                             pPC->GetRecord()->RemainGold))
        {
            BSAssertFail();
            return FALSE;
        }
        m_listQuery.push_back(std::string(szSql));
        return TRUE;
    }
    LogPrintf(0x2000000, INIT_FAILED, nLine);
    BSAssertFail();
    return FALSE;
}

BOOL AQ_StorageUpdater::BuildAddItem(DWORD dwCharID, CGObjPC* pPC, CGStorage* pStorage)
{
    char szSql[STORAGE_SQL_SIZE];
    int nLine;

    CGItem* pItem = pStorage->GetItem(m_Update.m_bySlot);
    if (!pItem)
    {
        nLine = 460;
        goto LogFailure;
    }
    if (!dwCharID)
    {
        nLine = 467;
        goto LogFailure;
    }
    CheckOptLevel(pItem, pPC);
    m_pItem = pItem;
    if (GObj_Cast(pItem)->IsGold())
        BSAssertFail();
    {
        __int64 nID64 = GObj_Cast(pItem)->GetID64();
        m_nSerial = pItem->GetSerial();
        if (nID64)
        {
            LogPrintf(0x2000000, INIT_FAILED, 602);
            BSAssertFail();
            LogAddItemFailure(pItem, m_Update.m_bySlot);
            return FALSE;
        }
    }
    {
        CInstanceItem* pRecord = pItem->GetRecord();
        HRESULT hr;
        if (GObj_Cast(pItem)->IsExpendables() == 1 || GObj_Cast(pItem)->IsContainerItem() == 1)
        {
            if (GObj_Cast(pItem)->IsSpecialty())
            {
                // The creator name must have 1 .. 12 characters.
                if (pRecord->CreaterName.size() - 1 > 11)
                {
                    LogPrintf(0x2000000, INIT_FAILED, 517);
                    return FALSE;
                }
                int nData = pRecord->Data;
                const char* pszCreater = pItem->GetCreaterName();
                DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{CALL _STRG_ADD_SPECIALTY (?, ?, %d,%d,%d,%d,%d, '%s')}",
                                      m_Update.m_byOperation, dwCharID, m_Update.m_bySlot,
                                      dwRefID, nData, pszCreater);
            }
            else if (pItem->IsAlchemyStone())
            {
                DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{CALL _STRG_ADD_ALCHEMYSTONE (?, ?, %d,%d, %d,%d,%d,%d)}",
                                      m_Update.m_byOperation, dwCharID, m_Update.m_bySlot,
                                      dwRefID, pRecord->OptLevel, pRecord->Data);
            }
            else if (GObj_Cast(pItem)->IsTypeID_3_3_14_2() == 1)
            {
                if (!BuildAddItemMagic(pItem, dwCharID, szSql))
                    return FALSE;
                hr = S_OK;
            }
            else
            {
                DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{CALL _STRG_ADD_EXPENDABLE (?, ?, %d,%d, %d,%d,%d)}",
                                      m_Update.m_byOperation, dwCharID, m_Update.m_bySlot,
                                      dwRefID, pRecord->Data);
            }
        }
        else if (GObj_Cast(pItem)->IsEquip() == 1)
        {
            if (pItem->HasMagParam())
            {
                if (!BuildAddItemMagic(pItem, dwCharID, szSql))
                    return FALSE;
                hr = S_OK;
            }
            else
            {
                DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{CALL _STRG_ADD_EQUIP_NORMAL (?, ?, %d,%d,%d, "
                                      "%d,%d,%I64d,%d)}",
                                      m_Update.m_byOperation, dwCharID, m_Update.m_bySlot,
                                      dwRefID, pRecord->OptLevel, pRecord->Variance,
                                      pRecord->Data);
            }
        }
        else
        {
            nLine = 595;
            goto LogFailure;
        }
        if (hr)
        {
            BSAssertFail();
            return FALSE;
        }
    }
    m_listQuery.push_back(std::string(szSql));
    return TRUE;

LogFailure:
    LogPrintf(0x2000000, INIT_FAILED, nLine);
    BSAssertFail();
    return FALSE;
}

BOOL AQ_StorageUpdater::BuildAddItemMagic(CGItem* pItem, DWORD dwCharID, char* pszSql)
{
    __int64 anParams[12];

    BYTE byCount = pItem->GetMagParamNum();
    if (!byCount)
    {
        LogPrintf(0x2000000, INIT_FAILED, 619);
        return FALSE;
    }
    if (byCount > 12)
        BSAssertFail();
    CInstanceItem* pRecord = pItem->GetRecord();
    memcpy(anParams, pRecord->MagParam, sizeof(anParams));
    DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
    if (StringCchPrintfA(pszSql, STORAGE_SQL_SIZE,
                         "{CALL _STRG_ADD_ITEM_MAGIC (?, ?, %d, %d,%d, %d,%d,%I64d,%d, %d",
                         m_Update.m_byOperation, dwCharID, m_Update.m_bySlot, dwRefID,
                         pRecord->OptLevel, pRecord->Variance, pRecord->Data, byCount))
    {
        BSAssertFail();
        return FALSE;
    }
    return AppendMagParams(pszSql, byCount, anParams, "%s)}", NULL);
}

BOOL AQ_StorageUpdater::BuildChestMove(CGObjPC* pPC)
{
    char szSql[STORAGE_SQL_SIZE];

    DWORD dwJID = GObj_Cast(pPC)->GetJID();
    DWORD dwCharID = pPC->GetCharID();
    if (!dwJID || !dwCharID)
    {
        LogPrintf(0x2000000, INIT_FAILED, 693);
        BSAssertFail();
        return FALSE;
    }
    if (m_Update.m_bySrcSlot == 0xFF && m_Update.m_bySlot == 0xFF)
    {
        // Gold only.
        BYTE byOperation = m_Update.m_byOperation;
        if (byOperation == 10 || byOperation == 11 || byOperation == 12)
        {
            pPC->ClearRecordDirty(3);
            if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                 "{?=CALL _UPDATE_USER_N_CHAR_GOLD (%d,%I64d, %d,%I64d)}", dwJID,
                                 pPC->m_nChestGold, dwCharID,
                                 pPC->GetRecord()->RemainGold))
            {
                BSAssertFail();
                return FALSE;
            }
        }
        else if (byOperation == 32 || byOperation == 33)
        {
            pPC->ClearRecordDirty(3);
            if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                 "{?=CALL _UPDATE_GUILD_N_CHAR_GOLD (%d,%I64d, %d,%I64d)}",
                                 pPC->GetGuildID(), pPC->m_nGuildChestGold, dwCharID,
                                 pPC->GetRecord()->RemainGold))
            {
                BSAssertFail();
                return FALSE;
            }
        }
        else
        {
            // Refused after the assert (the binary queues the statement buffer unwritten).
            BSAssertFail();
            return FALSE;
        }
        m_listQuery.push_back(std::string(szSql));
        return TRUE;
    }

    BYTE byFrom = m_Update.m_bySrcSlot;
    BYTE byTo = m_Update.m_bySlot;
    CGStorage* pStorage;
    switch (m_Update.m_byOperation)
    {
    case 2:
        if (byFrom < 13)
        {
            LogPrintf(0x2000000,
                      "Ooops! Trying to store equiped item to chest! [char: %s, from: %d, to: %d]",
                      GObj_Cast(pPC)->GetCharName(), byFrom, byTo);
            return FALSE;
        }
        pStorage = pPC->GetStorage(GOBJ_STORAGE_CHEST);
        break;
    case 3:
        if (byTo < 13)
        {
            LogPrintf(0x2000000,
                      "Ooops! Trying to get item from chest to equipset! [char: %s, from: %d, "
                      "to: %d]",
                      GObj_Cast(pPC)->GetCharName(), byFrom, byTo);
            return FALSE;
        }
        pStorage = pPC->GetStorage(GOBJ_STORAGE_INVENTORY);
        break;
    case 30:
        if (byFrom < 13)
        {
            LogPrintf(0x2000000,
                      "Ooops! Trying to store equiped item to guild chest! [char: %s, from: %d, "
                      "to: %d]",
                      GObj_Cast(pPC)->GetCharName(), byFrom, byTo);
            return FALSE;
        }
        pStorage = pPC->GetStorage(GOBJ_STORAGE_GUILD_CHEST);
        break;
    case 31:
        if (byTo < 13)
        {
            LogPrintf(0x2000000,
                      "Ooops! Trying to get item from guildchest to equipset! [char: %s, from: "
                      "%d, to: %d]",
                      GObj_Cast(pPC)->GetCharName(), byFrom, byTo);
            return FALSE;
        }
        pStorage = pPC->GetStorage(GOBJ_STORAGE_INVENTORY);
        break;
    case 35:
        if (byTo < 13)
        {
            LogPrintf(0x2000000,
                      "Ooops! Trying to get item from AvatarInventory to equipset! [char: %s, "
                      "from: %d, to: %d]",
                      GObj_Cast(pPC)->GetCharName(), byFrom, byTo);
            return FALSE;
        }
        pStorage = pPC->GetStorage(GOBJ_STORAGE_INVENTORY);
        break;
    case 36:
        if (byFrom < 13)
        {
            LogPrintf(0x2000000,
                      "Ooops! Trying to move equiped item to AvatarInventory! [char: %s, from: "
                      "%d, to: %d]",
                      GObj_Cast(pPC)->GetCharName(), byFrom, byTo);
            return FALSE;
        }
        pStorage = pPC->GetStorage(GOBJ_STORAGE_AVATAR);
        break;
    default:
        LogPrintf(0x2000000, INIT_FAILED_1, 814);
        BSAssertFail();
        return FALSE;
    }
    CGItem* pItem = pStorage->GetItem(byTo);
    if (!pItem)
        return FALSE;
    pItem->ClearRecordDirty(2);
    if (m_Update.m_byOperation == 35)
    {
        for (UINT i = 0; i < m_Update.m_vecSub.size(); ++i)
        {
            int nData = pItem->GetRecord()->Data;
            STORAGE_UPDATE& sub = m_Update.m_vecSub.at(i);
            BYTE bySubTo = m_Update.m_vecSub.at(i).m_bySlot;
            BYTE bySubFrom = m_Update.m_vecSub.at(i).m_bySrcSlot;
            if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                 "{?=CALL _STRG_MOVE_ITEM (%d,%d,%d,%d,%d,%d,%d,0)}",
                                 sub.m_byOperation, dwJID, dwCharID, pPC->GetGuildID(),
                                 bySubFrom, bySubTo, nData))
            {
                BSAssertFail();
                return FALSE;
            }
            m_listQuery.push_back(std::string(szSql));
        }
    }
    if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                         "{?=CALL _STRG_MOVE_ITEM (%d,%d,%d,%d,%d,%d,%d,0)}",
                         m_Update.m_byOperation, dwJID, dwCharID, pPC->GetGuildID(),
                         m_Update.m_bySrcSlot, m_Update.m_bySlot, pItem->GetRecord()->Data))
    {
        BSAssertFail();
        return FALSE;
    }
    m_listQuery.push_back(std::string(szSql));
    if (m_Update.m_byOperation == 2)
    {
        pPC->ClearRecordDirty(3);
        if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                             "{?=CALL _UPDATE_USER_N_CHAR_GOLD (%d,%I64d, %d,%I64d)}", dwJID,
                             pPC->m_nChestGold, dwCharID,
                             pPC->GetRecord()->RemainGold))
        {
            BSAssertFail();
            return FALSE;
        }
        m_listQuery.push_back(std::string(szSql));
    }
    else if (m_Update.m_byOperation == 30)
    {
        pPC->ClearRecordDirty(3);
        if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                             "{?=CALL _UPDATE_CHAR_GOLD_FOR_GUILDCHEST (%d,%I64d)}", dwCharID,
                             pPC->GetRecord()->RemainGold))
        {
            BSAssertFail();
            return FALSE;
        }
        m_listQuery.push_back(std::string(szSql));
    }
    return TRUE;
}

BOOL AQ_StorageUpdater::BuildRestoreSoldItem(CGObjPC* pPC, CGStorage* pStorage, DWORD dwCharID)
{
    char szSql[STORAGE_SQL_SIZE];
    int nLine;

    CGItem* pItem = pStorage->GetItem(m_Update.m_bySlot);
    if (!pItem)
    {
        nLine = 1138;
        goto LogFailure;
    }
    if (!dwCharID)
    {
        nLine = 1145;
        goto LogFailure;
    }
    CheckOptLevel(pItem, pPC);
    m_pItem = pItem;
    if (GObj_Cast(pItem)->IsGold())
        BSAssertFail();
    {
        __int64 nGold = pPC->GetRecord()->RemainGold;
        __int64 nID64 = GObj_Cast(pItem)->GetID64();
        m_nSerial = pItem->GetSerial();
        if (nID64)
        {
            LogPrintf(0x2000000, INIT_FAILED, 1289);
            BSAssertFail();
            LogAddItemFailure(pItem, m_Update.m_bySlot);
            return FALSE;
        }
        CInstanceItem* pRecord = pItem->GetRecord();
        HRESULT hr;
        if (GObj_Cast(pItem)->IsExpendables() == 1 || GObj_Cast(pItem)->IsContainerItem() == 1)
        {
            if (GObj_Cast(pItem)->IsSpecialty())
            {
                if (pRecord->CreaterName.size() - 1 > 11)
                {
                    LogPrintf(0x2000000, INIT_FAILED, 1190);
                    return FALSE;
                }
                int nData = pRecord->Data;
                const char* pszCreater = pItem->GetCreaterName();
                DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{CALL _STRG_RESTORE_SOLDITEM_SPECIALTY (?, ?, "
                                      "%d,%d,%d,%d,%d,%I64d, '%s')}",
                                      m_Update.m_byOperation, dwCharID, m_Update.m_bySlot,
                                      dwRefID, nData, nGold, pszCreater);
            }
            else if (pItem->IsAlchemyStone())
            {
                DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{CALL _STRG_RESTORE_SOLDITEM_ALCHEMYSTONE (?, ?, %d,%d, "
                                      "%d,%d,%d,%d, %I64d)}",
                                      m_Update.m_byOperation, dwCharID, m_Update.m_bySlot,
                                      dwRefID, pRecord->OptLevel, pRecord->Data, nGold);
            }
            else if (GObj_Cast(pItem)->IsTypeID_3_3_14_2() == 1)
            {
                if (!BuildRestoreSoldItemMagic(pItem, dwCharID, nGold, szSql))
                    return FALSE;
                hr = S_OK;
            }
            else
            {
                DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{CALL _STRG_RESTORE_SOLDITEM_EXPENDABLE (?, ?, %d,%d, "
                                      "%d,%d,%d, %I64d)}",
                                      m_Update.m_byOperation, dwCharID, m_Update.m_bySlot,
                                      dwRefID, pRecord->Data, nGold);
            }
        }
        else if (GObj_Cast(pItem)->IsEquip() == 1)
        {
            if (pItem->HasMagParam())
            {
                if (!BuildRestoreSoldItemMagic(pItem, dwCharID, nGold, szSql))
                    return FALSE;
                hr = S_OK;
            }
            else
            {
                DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
                hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                      "{CALL _STRG_RESTORE_SOLDITEM_EQUIP_NORMAL (%I64d, ?, ?, "
                                      "%d,%d,%d, %d,%d,%I64d,%d, %I64d)}",
                                      m_Update.m_nValue, m_Update.m_byOperation, dwCharID,
                                      m_Update.m_bySlot, dwRefID, pRecord->OptLevel,
                                      pRecord->Variance, pRecord->Data, nGold);
            }
        }
        else
        {
            nLine = 1282;
            goto LogFailure;
        }
        if (hr)
        {
            BSAssertFail();
            return FALSE;
        }
    }
    m_listQuery.push_back(std::string(szSql));
    return TRUE;

LogFailure:
    LogPrintf(0x2000000, INIT_FAILED, nLine);
    BSAssertFail();
    return FALSE;
}

BOOL AQ_StorageUpdater::BuildRestoreSoldItemMagic(CGItem* pItem, DWORD dwCharID, __int64 nGold,
                                                  char* pszSql)
{
    __int64 anParams[12];

    BYTE byCount = pItem->GetMagParamNum();
    if (!byCount)
    {
        LogPrintf(0x2000000, INIT_FAILED, 1057);
        return FALSE;
    }
    if (byCount > 12)
        BSAssertFail();
    CInstanceItem* pRecord = pItem->GetRecord();
    memcpy(anParams, pRecord->MagParam, sizeof(anParams));
    DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
    if (StringCchPrintfA(pszSql, STORAGE_SQL_SIZE,
                         "{CALL _STRG_RESTORE_SOLDITEM_ITEM_MAGIC (%I64d, ?, ?, %d, %d,%d, "
                         "%d,%d,%I64d,%d, %d",
                         m_Update.m_nValue, m_Update.m_byOperation, dwCharID, m_Update.m_bySlot,
                         dwRefID, pRecord->OptLevel, pRecord->Variance, pRecord->Data, byCount))
    {
        BSAssertFail();
        return FALSE;
    }
    return AppendMagParams(pszSql, byCount, anParams, "%s,%I64d)}", &nGold);
}

BOOL AQ_StorageUpdater::BuildBuyCashItem(CGObjPC* pPC)
{
    char szSql[STORAGE_SQL_SIZE];

    CGItem* pItem = (pPC->GetStorage(GOBJ_STORAGE_INVENTORY))->GetItem(m_Update.m_bySlot);
    if (!pItem)
    {
        LogPrintf(0x2000000, INIT_FAILED_2, 335);
        BSAssertFail();
        return FALSE;
    }
    if (!GObj_Cast(pItem)->IsCashItem())
    {
        BSAssertFail();
        return FALSE;
    }
    m_pItem = pItem;
    if (GObj_Cast(pItem)->GetID64())
    {
        LogPrintf(0x2000000, "CashItem DBID is not null!! Line: %d", 351);
        BSAssertFail();
        return FALSE;
    }
    CInstanceItem* pRecord = pItem->GetRecord();
    if (GObj_Cast(pItem)->IsExpendables() == 1 || GObj_Cast(pItem)->IsContainerSummonerItem() == 1)
    {
        m_nSerial = 0;
        int nData = pItem->GetRecord()->Data;
        DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
        DWORD dwCharID = pPC->GetCharID();
        DWORD dwJID = GObj_Cast(pPC)->GetJID();
        if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                             "{CALL _STRG_BUY_CASHITEM_EXP (?, ?, %d,%d,%d, %d,%d, ?,?,?)}", dwJID,
                             dwCharID, m_Update.m_bySlot, dwRefID, nData))
        {
            BSAssertFail();
            return FALSE;
        }
    }
    else
    {
        if (GObj_Cast(pItem)->IsEquip() != 1)
        {
            BSAssertFail();
            LogPrintf(0x2000000, "Trying to add CashItem, is not in service!");
            return FALSE;
        }
        m_nSerial = 0;
        DWORD dwRefID = GObj_Cast(pItem)->GetRefObjID();
        DWORD dwCharID = pPC->GetCharID();
        DWORD dwJID = GObj_Cast(pPC)->GetJID();
        if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                             "{CALL _STRG_BUY_CASHITEM_EQUIP_NORMAL (?, ?, %d,%d,%d, "
                             "%d,%d,%I64d, %d, ?,?,?)}",
                             dwJID, dwCharID, m_Update.m_bySlot, dwRefID, pRecord->OptLevel,
                             pRecord->Variance, pRecord->Data))
        {
            BSAssertFail();
            return FALSE;
        }
    }
    if (!lstrlenA(szSql))
        return FALSE;
    m_listQuery.push_back(std::string(szSql));
    return TRUE;
}

bool AQ_StorageUpdater::DoWorkBuyCashItem()
{
    DBParamList params;
    DB_PARAM param;
    memset(&param, 0, sizeof(param));
    param.nType = DBPARAM_BIGINT;
    param.nIOType = SQL_PARAM_INPUT_OUTPUT;
    params.push_back(param);
    param.llValue = m_nSerial;
    params.push_back(param);
    // The INTEGER parameters keep the high DWORD of the previous value (not bound).
    param.nValue = (int)m_Update.m_adwParam[1];
    param.nType = DBPARAM_INTEGER;
    params.push_back(param);
    param.nValue = (int)m_Update.m_adwParam[2];
    params.push_back(param);
    param.nValue = (int)m_Update.m_adwParam[3];
    params.push_back(param);
    if (m_listQuery.size() != 1)
        BSAssertFail();
    const std::string& strQuery = m_listQuery.front();
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithParams(g_pShardDB->GetSession(), 0, strQuery.c_str(),
                                                  &params);
    if (nResult & ~1)
    {
        LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, strQuery.c_str());
        return false;
    }
    DBParamList::iterator it = params.begin();
    m_nResult = it->llValue;
    if (m_nResult <= 0)
        return false;
    ++it;
    m_nSerial = it->llValue;
    ++it;
    m_Update.m_adwParam[1] = (DWORD)it->nValue;
    ++it;
    m_Update.m_adwParam[2] = (DWORD)it->nValue;
    ++it;
    m_Update.m_adwParam[3] = (DWORD)it->nValue;
    m_Update.m_nItemSerial = m_nSerial;
    return true;
}

bool AQ_StorageUpdater::Execute()
{
    if (m_listQuery.size() == 0)
    {
        LogPrintf(0x2000000, "AQ_StorageUpdater::DoWork() Failed! - %d", 1731);
        return false;
    }
    if (m_nResult)
        BSAssertFail();
    m_nResult = 0;
    if (m_Update.m_byOperation == 24)
        return DoWorkBuyCashItem();

    if (!HasItemResult())
    {
        // Every statement returns an int (bound into the low DWORD of m_nResult).
        UINT nDone = 0;
        for (StringList::iterator it = m_listQuery.begin(); it != m_listQuery.end(); ++it)
        {
            InterlockedIncrement(&g_lQueryCount);
            m_nResult = 0;
            if (!g_pShardDB)
                BSAssertFail();
            int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                               it->c_str(), 3, &m_nResult);
            if (nResult & ~1)
            {
                LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, it->c_str());
                break;
            }
            if ((int)m_nResult <= 0)
            {
                LogPrintf(0x2000000, "Stroage Query is failed!!: [rvalue: %d][%s]",
                          (int)m_nResult, it->c_str());
                return false;
            }
            ++nDone;
        }
        if (m_listQuery.size() <= 1)
            return (int)m_nResult > 0;
        return nDone == m_listQuery.size();
    }

    // The only statement returns the new item ID and its serial.
    DBParamList params;
    DB_PARAM param;
    memset(&param, 0, sizeof(param));
    param.nType = DBPARAM_BIGINT;
    param.nIOType = SQL_PARAM_INPUT_OUTPUT;
    params.push_back(param);
    param.llValue = m_nSerial;
    params.push_back(param);
    if (m_listQuery.size() != 1)
        BSAssertFail();
    const std::string& strQuery = m_listQuery.front();
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithParams(g_pShardDB->GetSession(), 0, strQuery.c_str(),
                                                  &params);
    if (nResult & ~1)
    {
        LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, strQuery.c_str());
        return false;
    }
    DBParamList::iterator itParam = params.begin();
    m_nResult = itParam->llValue;
    if (m_nResult <= 0)
        return false;
    ++itParam;
    m_nSerial = itParam->llValue;
    m_Update.m_nItemSerial = m_nSerial;

    if (NeedsBindingOptions())
    {
        CGObjPC* pOwner = m_Update.m_pPC2;
        if (!pOwner)
        {
            LogPrintf(0x2000000, DOWORK_FAILED, 1787);
            BSAssertFail();
            return false;
        }
        CGItem* pItem = (pOwner->GetStorage(GOBJ_STORAGE_INVENTORY))->GetItem(m_Update.m_bySlot);
        if (!pItem)
        {
            LogPrintf(0x2000000, DOWORK_FAILED, 1794);
            BSAssertFail();
            return false;
        }
        if (GObj_Cast(pItem)->IsEquip())
        {
            pItem->GetRecord()->SetBindingOptionsDBID(m_nResult);
            if (BuildBindingOptions(pItem) == 1 && !DoWorkAddBindingOption())
                return false;
        }
    }
    if (NeedsRentInfo() == 1)
    {
        CGObjPC* pOwner = m_Update.m_pPC2;
        if (!pOwner)
        {
            LogPrintf(0x2000000, DOWORK_FAILED, 1839);
            BSAssertFail();
            return false;
        }
        CGItem* pItem = (pOwner->GetStorage(GOBJ_STORAGE_INVENTORY))->GetItem(m_Update.m_bySlot);
        if (!pItem)
        {
            LogPrintf(0x2000000, DOWORK_FAILED, 1846);
            BSAssertFail();
            return false;
        }
        if (pItem->IsRentItem() == 1)
        {
            if (!pItem->GetRecord()->SetRentItemDBID(m_nResult))
            {
                LogPrintf(0x2000000, DOWORK_FAILED, 1856);
                BSAssertFail();
                return false;
            }
            if (BuildRentInfo(pItem) == 1)
            {
                if (!DoWorkAddRentInfo())
                    return false;
            }
            else
            {
                LogPrintf(0x2000000, DOWORK_FAILED, 1872);
                BSAssertFail();
            }
        }
    }
    return true;
}

BOOL AQ_StorageUpdater::BuildBindingOptions(CGItem* pItem)
{
    char szSql[STORAGE_SQL_SIZE];

    memset(szSql, 0, sizeof(szSql));
    for (BYTE byType = 1; byType < 3; ++byType)
    {
        CInstanceItem::BindingOptionList* pList = pItem->FindBindingOptions(byType);
        if (!pList)
            continue;
        for (CInstanceItem::BindingOptionList::iterator it = pList->begin(); it != pList->end();
             ++it)
        {
            CInstanceBindingOptionWithItem* pOption = *it;
            if (StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                 "{?=CALL _Bind_Option_Manager (%d, %I64d, %d, %d, %d, %d, %d, "
                                 "%d, %d)}",
                                 3, pOption->nItemDBID, pOption->bOptType, pOption->nSlot,
                                 pOption->nOptID, pOption->nOptLvl, pOption->nOptValue,
                                 pOption->nParam1, pOption->nParam2))
            {
                BSAssertFail();
                return FALSE;
            }
            m_listBindQuery.push_back(std::string(szSql, strlen(szSql)));
            m_listOption.push_back(*it);
        }
    }
    return m_listBindQuery.size() != 0;
}

bool AQ_StorageUpdater::DoWorkAddBindingOption()
{
    OptionList::iterator itOption = m_listOption.begin();
    for (StringList::iterator it = m_listBindQuery.begin(); it != m_listBindQuery.end();
         ++it, ++itOption)
    {
        DBParamList params;
        PushBindOptionParams(&params, *itOption);
        if (!g_pShardDB)
            BSAssertFail();
        int nResult = CDatabase::ExecDirectWithParams(g_pShardDB->GetSession(), 0, it->c_str(),
                                                      &params);
        if (nResult & ~1)
        {
            LogPrintf(0x2000000, "DB Query Error(%d): %s", nResult, it->c_str());
            return false;
        }
        if (params.front().nValue < 0)
        {
            LogPrintf(0x1000000, "## Stored procedure Error(%d): %s ## %s %s %d",
                      params.front().nValue, it->c_str(), STORAGE_SOURCE_FILE,
                      "AQ_StorageUpdater::DoWork_AddBindingOption", 1366);
            return false;
        }
    }
    return true;
}

BOOL AQ_StorageUpdater::BuildRentInfo(CGItem* pItem)
{
    char szSql[STORAGE_SQL_SIZE];

    if (AQ_FormatRentInfo(szSql, pItem))
    {
        BSAssertFail();
        return FALSE;
    }
    m_listRentQuery.push_back(std::string(szSql, strlen(szSql)));
    return m_listRentQuery.size() != 0;
}

bool AQ_StorageUpdater::DoWorkAddRentInfo()
{
    if (m_listRentQuery.size() != 1)
        BSAssertFail();
    return AQ_ExecRentInfo(m_listRentQuery.front(), "AQ_StorageUpdater::DoWork_AddRentInfo",
                           1449);
}

BOOL AQ_StorageUpdater::SetItemDBID(CGStorage* pStorage)
{
    if (m_listQuery.size() != 1)
        BSAssertFail();
    CGItem* pItem = pStorage->GetItem(m_Update.m_bySlot);
    if (!pItem)
    {
        LogPrintf(0x2000000, "There are no Item to set DBID! SP operation[%d] sub operation[%d]",
                  m_Update.m_byOperation, m_Update.m_byMoveType);
        if (m_Update.m_pPC2)
        {
            CGObjPC* pOwner = m_Update.m_pPC2;
            const char* pszName = GObj_Cast(pOwner)->GetCharName();
            DWORD dwRefID = ((CGObjChar*)pOwner)->GetRefID();
            LogPrintf(0x2000001, "StorageOwner : RefID(%d), CharName(%s)", dwRefID, pszName);
        }
        if (m_Update.m_pPC)
        {
            // The 64-bit CharID is passed to a %d.
            LogPrintf(0x2000001, "QueryOwner CharID(%d)", m_Update.m_pPC->GetCharID64());
        }
        return FALSE;
    }
    if (!m_pItem)
    {
        LogPrintf(0x2000000, "Itemp Pointer is NULL for Integrity Check!!");
        return FALSE;
    }
    if (pItem != m_pItem)
    {
        LogPrintf(0x2000000, "There are different item to set Item DBID");
        return FALSE;
    }
    if (!m_nResult)
    {
        LogPrintf(0x2000000, "Setting Item DBID is 0!: %I64d", (__int64)0);
        return FALSE;
    }
    if (m_Update.m_byOperation == 42)
        return ((CGItemStorage*)pItem)->LoadEmptyStorage(m_nResult) ? TRUE : FALSE;
    GObj_Cast(pItem)->SetID64(m_nResult);
    pItem->SetSerial(m_nSerial);
    if (m_Update.m_byOperation == 34 && m_Update.m_nValue > 0 && m_nResult != m_Update.m_nValue)
        pItem->GetRecord()->SetBindingOptionsDBID(m_nResult);
    return TRUE;
}

bool AQ_StorageUpdater::OnComplete()
{
    if (m_nResult > 0)
    {
        CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
        CGObjChar* pOwner = CGame::FindObjectByID(m_dwOwnerID);
        m_Update.m_pPC = pPC;
        m_Update.m_pPC2 = (CGObjPC*)pOwner;
        if (pOwner)
        {
            CGStorage* pStorage = NULL;
            switch (m_Update.m_byOperation)
            {
            case 0:
            case 16:
                if (m_Update.m_byMoveType == 2)
                    pStorage = &pOwner->m_Inventory;
                break;
            case 6:
            case 14:
            case 17:
            case 21:
            case 28:
            case 34:
            case 42:
                pStorage = &pOwner->m_Inventory;
                break;
            case 1:
            case 29:
                // Operation 29 (guild chest) also looks into the chest.
                if (m_Update.m_byMoveType == 2)
                {
                    if (!GObj_Cast(pOwner)->IsPC())
                        BSAssertFail();
                    pStorage = static_cast<CGObjPC*>(pOwner)->GetStorage(GOBJ_STORAGE_CHEST);
                }
                break;
            }
            if (pStorage && !SetItemDBID(pStorage))
            {
                if (pPC)
                    pPC->Disconnect(4);
                if (GObj_Cast(pOwner)->IsPC())
                    ((CGObjPC*)pOwner)->Disconnect(4);
            }
        }
        if (pPC && GObj_Cast(pPC)->GetJID() == m_dwJID)
            pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    }
    return true;
}

bool AQ_StorageUpdater::OnFail()
{
    if (HasItemResult())
        LogPrintf(0x2000000, "Storage Operation Failed!!! [OperationType: %d, ErrorCode: %I64d]",
                  m_Update.m_byOperation, m_nResult);
    else
        LogPrintf(0x2000000, "Storage Operation Failed!!! [OperationType: %d, ErrorCode: %d]",
                  m_Update.m_byOperation, (int)m_nResult);
    std::string strQuery;
    for (StringList::iterator it = m_listQuery.begin(); it != m_listQuery.end(); ++it)
    {
        strQuery.assign(*it, 0, std::string::npos);
        LogPrintf(0x1000000, "Query: %s", strQuery.c_str());
    }
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC && GObj_Cast((CGObjChar*)pPC)->IsPC() && GObj_Cast(pPC)->GetJID() == m_dwJID)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_SlotUpdater::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_Update.Reset();
    m_dwJID = 0;
    m_dwOwnerID = 0;
    m_listQuery.clear();
}

BOOL AQ_SlotUpdater::Init(STORAGE_UPDATE* pUpdate)
{
    int nLine;

    InitOwner();
    m_listQuery.clear();
    m_Update = *pUpdate;
    if (!m_Update.m_adwParam[0])
    {
        nLine = 2314;
        goto LogFailure;
    }
    {
        CGObjPC* pPC = m_Update.m_pPC;
        CGObjPC* pOwner = m_Update.m_pPC2;
        if (!pPC || !pOwner)
        {
            nLine = 2323;
            goto LogFailure;
        }
        BYTE byOperation = m_Update.m_byOperation;
        if ((byOperation == 16 || byOperation == 17 || byOperation == 18 || byOperation == 19 ||
             byOperation == 20) && !GObj_Cast((CGObjChar*)pOwner)->IsCOS())
        {
            nLine = 2330;
            goto LogFailure;
        }
        if (!pOwner->GetCharID())
        {
            nLine = 2338;
            goto LogFailure;
        }
        m_dwJID = GObj_Cast(pPC)->GetJID();
        m_dwOwnerID = GObj_GetObjectID(pOwner);
        CGItem* pItem = NULL;
        switch (m_Update.m_byOperation)
        {
        case 0:
        case 1:
        case 16:
            if (m_Update.m_byMoveType != 1)
            {
                BSAssertFail();
                return FALSE;
            }
            break;
        case 9:
        case 20:
            pItem = ((CGObjChar*)pOwner)->GetInventoryItem(m_Update.m_bySrcSlot);
            break;
        case 6:
        case 17:
        case 28:
            // A stack that is not full yet keeps no statement.
            pItem = ((CGObjChar*)pOwner)->GetInventoryItem(m_Update.m_bySlot);
            if (pItem && !GObj_Cast(pItem)->IsCashItem() && !GObj_Cast(pItem)->IsQuest_n_EventItem() && !GObj_Cast(pItem)->IsGoldType1() &&
                (WORD)pItem->GetStockCount() < pItem->GetMaxStack())
            {
                pItem = NULL;
            }
            break;
        default:
            BSAssertFail();
            return FALSE;
        }
        m_dwJID = GObj_Cast(pPC)->GetJID();
        m_dwOwnerID = GObj_GetObjectID(pOwner);
        if (pItem)
        {
            if (!pItem->HasID64())
            {
                BSAssertFail();
                return TRUE;
            }
            std::string strQuery;
            pItem->GetRecord()->BuildUpdate(strQuery, 2);
            m_listQuery.push_back(strQuery);
        }
        return TRUE;
    }

LogFailure:
    LogPrintf(0x2000000, SLOT_INIT_FAILED, nLine);
    BSAssertFail();
    return FALSE;
}

bool AQ_SlotUpdater::Execute()
{
    for (StringList::iterator it = m_listQuery.begin(); it != m_listQuery.end(); ++it)
    {
        InterlockedIncrement(&g_lQueryCount);
        if (!g_pShardDB)
            BSAssertFail();
        int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                           it->c_str(), 0, NULL);
        if (nResult & ~1)
        {
            LogPrintf(0x2000000, "AQ_SlotUpdater::DB Query Error(%d): %s", nResult, it->c_str());
            return false;
        }
    }
    return true;
}

bool AQ_SlotUpdater::OnComplete()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    CGObjChar* pOwner = CGame::FindObjectByID(m_dwOwnerID);
    m_Update.m_pPC = pPC;
    m_Update.m_pPC2 = (CGObjPC*)pOwner;
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_SlotUpdater::OnFail()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC && GObj_Cast((CGObjChar*)pPC)->IsPC() && GObj_Cast(pPC)->GetJID() == m_dwJID)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

// ---------------------------------------------------------------------------------------------
// AQ_StorageExpander

AQ_StorageExpander::AQ_StorageExpander()
{
    m_nType = 17;
    m_dwJID = 0;
    m_dwOwnerID = 0;
}

void AQ_StorageExpander::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_dwJID = 0;
    m_dwOwnerID = 0;
    m_strQuery.clear();
}

BOOL AQ_StorageExpander::Init(CGObjPC* pPC, int nAmount, int nKind)
{
    InitOwner();
    if (!pPC)
        return FALSE;
    m_dwJID = GObj_Cast(pPC)->GetJID();
    m_dwOwnerID = GObj_GetObjectID(pPC);
    m_nKind = nKind;
    if (nKind == 0)
    {
        CInstancePC* pRecord = pPC->GetRecord();
        pRecord->SetColumn(&InstancePCData::InventorySize, pRecord->InventorySize + nAmount);
        if (!pRecord->BuildUpdate(m_strQuery, 8))
            return FALSE;
    }
    else if (nKind == 3)
    {
        CDBRecord* pRecord = pPC->m_pRecord21D8;
        ((CInstanceChestInfo*)pRecord)->AddChestSize((BYTE)nAmount);
        if (!pRecord->BuildUpdate(m_strQuery, 2))
            return FALSE;
    }
    else
    {
        return FALSE;
    }
    return m_strQuery.size() != 0;
}

bool AQ_StorageExpander::Execute()
{
    InterlockedIncrement(&g_lQueryCount);
    if (!g_pShardDB)
        BSAssertFail();
    int nResult = CDatabase::ExecDirectWithReturnValue(g_pShardDB->GetSession(), 0,
                                                       m_strQuery.c_str(), 0, NULL);
    if (nResult & ~1)
    {
        LogPrintf(0x2000000, "AQ_StorageExpander::DB Query Error(%d): %s", nResult,
                  m_strQuery.c_str());
        return false;
    }
    return true;
}

bool AQ_StorageExpander::OnComplete()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
    return true;
}

bool AQ_StorageExpander::OnFail()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_StorageExpander::OnPost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_StorageExpander::OnUnpost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}

// ---------------------------------------------------------------------------------------------
// The package order of an update

// sub_459DB0
WORD CPackageItem::GetStockShopGroupID() const
{
    if (!m_pRecord18)
        BSAssertFail();
    const std::string& strCodeName = GetStockRecord()->RefShopGroupCodeName;
    // sub_462880 is the game server's copy of CReferenceData::FindShopGroup (the reference data of the
    // game server starts with the CReferenceData members: the map +0x1F0).
    RefShopGroup* pShopGroup = (GetSingleton_CGameReferenceData())->FindShopGroup(strCodeName,
        (int)m_pRef->Country);
    if (!pShopGroup)
        BSAssertFail();
    return pShopGroup->ID;
}

// sub_459E00
DWORD CPackageItem::GetRefID() const
{
    if (!m_pRef)
        BSAssertFail();
    return m_pRef->ID;
}

// ---------------------------------------------------------------------------------------------
// AQ_StorageUpdaterForPacakageItem

AQ_StorageUpdaterForPacakageItem::AQ_StorageUpdaterForPacakageItem()
{
    m_dwJID = 0;
    m_dwCharID = 0;
    m_nType = 18;
    m_dwOwnerID = 0;
    m_n68 = 0;
    m_vecRows.clear();
}

AQ_StorageUpdaterForPacakageItem::~AQ_StorageUpdaterForPacakageItem()
{
    AQ_StorageUpdaterForPacakageItem::ReleaseId();
}

void AQ_StorageUpdaterForPacakageItem::ReleaseId()
{
    COverlapJob::ReleaseId();
    m_vecItems.clear();
    m_vecPriced.clear();
    m_vec48.clear();
    // m_dwJID stays.
    m_n68 = 0;
    m_dwOwnerID = 0;
    m_dwCharID = 0;
    m_strQuery.clear();
    m_strRentQuery.clear();
    for (RowVector::iterator it = m_vecRows.begin(); it != m_vecRows.end(); ++it)
        operator delete(*it);
    m_vecRows.clear();
}

BOOL AQ_StorageUpdaterForPacakageItem::Init(STORAGE_UPDATE* pUpdate)
{
    char szSql[STORAGE_SQL_SIZE];
    int nLine;

    InitOwner();
    m_Update = *pUpdate;
    CGObjPC* pPC = m_Update.m_pPC;
    CGObjPC* pOwner = m_Update.m_pPC2;
    if (!pPC || !pOwner)
    {
        nLine = 2646;
        goto LogFailure;
    }
    {
        BYTE byOperation = m_Update.m_byOperation;
        if ((byOperation == 16 || byOperation == 17 || byOperation == 18 || byOperation == 19 ||
             byOperation == 20) && !GObj_Cast((CGObjChar*)pOwner)->IsCOS())
        {
            nLine = 2653;
            goto LogFailure;
        }
        DWORD dwOwnerCharID = pOwner->GetCharID();
        if (!dwOwnerCharID)
        {
            nLine = 2661;
            goto LogFailure;
        }
        m_dwJID = GObj_Cast(pPC)->GetJID();
        m_dwCharID = pPC->GetCharID();
        m_dwOwnerID = GObj_GetObjectID(pOwner);
        const CPackageItem* pOrder = (const CPackageItem*)m_Update.m_dwPackageOrder;
        if (!pOrder)
            BSAssertFail();
        const RefPrice& price = m_Update.GetPrice();
        __int64 nSilk = price.GetSilkCost();
        __int64 nGold = pPC->GetRecord()->RemainGold;
        if (nGold < 0 || price.aCost[1] < 0 || price.aCost[2] < 0 || nSilk < 0 ||
            price.aCost[4] < 0)
        {
            BSAssertFail();
        }
        DWORD dwMask = price.dwMask;
        const char* pszName = pPC->GetName2();
        HRESULT hr;
        if (pOrder->m_pRecord18)
        {
            DWORD dwValue = pOrder->GetRefID();
            WORD wStock = pOrder->GetStockShopGroupID();
            hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                  "{CALL _STRG_ADD_PACKAGEITEM_WITH_STOCKQUANTITY "
                                  "(%d,%d,%d,%d,%d,%d,%I64d,%d,%d,%d,%d,'%s')}",
                                  m_Update.m_byOperation, dwOwnerCharID, dwMask, wStock, dwValue,
                                  (short)m_Update.m_wCount, nGold, (int)price.aCost[1],
                                  (int)price.aCost[2], (int)nSilk, (int)price.aCost[4], pszName);
        }
        else
        {
            DWORD dwValue = pOrder->GetRefID();
            hr = StringCchPrintfA(szSql, STORAGE_SQL_SIZE,
                                  "{CALL _STRG_ADD_PACKAGEITEM "
                                  "(%d,%d,%d,%d,%d,%I64d,%d,%d,%d,%d,'%s')}",
                                  m_Update.m_byOperation, dwOwnerCharID, dwMask, dwValue,
                                  (short)m_Update.m_wCount, nGold, (int)price.aCost[1],
                                  (int)price.aCost[2], (int)nSilk, (int)price.aCost[4], pszName);
        }
        if (hr)
        {
            BSAssertFail();
            return FALSE;
        }
        m_strQuery = szSql;
        return TRUE;
    }

LogFailure:
    LogPrintf(0x2000000, PACKAGE_INIT_FAILED, nLine);
    BSAssertFail();
    return FALSE;
}

PACKAGE_ITEM_ROW* AQ_StorageUpdaterForPacakageItem::AllocRow()
{
    PACKAGE_ITEM_ROW* pRow = (PACKAGE_ITEM_ROW*)operator new(sizeof(PACKAGE_ITEM_ROW));
    m_vecRows.push_back(pRow);
    return pRow;
}

int AQ_StorageUpdaterForPacakageItem::OnQueryRow(DWORD_PTR dwQuery, DWORD_PTR /*dwUnused*/)
{
    PackageItemQuery* pQuery = (PackageItemQuery*)dwQuery;
    if (!pQuery->m_bRowFetched)
    {
        // Before each row: a new row buffer.
        if (pQuery->m_bNoRow)
            pQuery->m_bNoRow = 0;
        PACKAGE_ITEM_ROW* pRow = AllocRow();
        pQuery->m_pBuffer = (BYTE*)pRow;
        pQuery->m_nRowSize = sizeof(PACKAGE_ITEM_ROW);
        pQuery->m_nBufferSize = sizeof(PACKAGE_ITEM_ROW);
        memset(pRow, 0, sizeof(PACKAGE_ITEM_ROW));
        return 1;
    }
    PACKAGE_ITEM_ROW* pRow = (PACKAGE_ITEM_ROW*)pQuery->m_pBuffer;
    switch (pRow->byOperation)
    {
    case 8:
    case 19:
    case 24:
    case 43:
        switch (pRow->byKind)
        {
        case 0:
            if (pRow->bySubKind == 1)
                m_vecItems.push_back(pRow);
            else if (pRow->bySubKind == 2)
                m_vec48.push_back(pRow);
            return 1;
        case 1:
            {
                // Currencies 1, 2, 4, 3 and 5 (the type table is fetched before each test).
                static const DWORD s_adwBits[5] = { 0x02, 0x04, 0x10, 0x08, 0x20 };
                for (int i = 0; i < 5; ++i)
                {
                    DWORD dwMask = (DWORD)pRow->nValue;
                    RefPrice::GetCurrencyTypeTable();
                    if (dwMask & s_adwBits[i])
                    {
                        m_vecPriced.push_back(pRow);
                        return 1;
                    }
                }
                BSAssertFail();
            }
            return 1;
        case 2:
            m_n68 = (__int64)pRow->dwSlot;
            return 1;
        default:
            return 1;
        }
    default:
        BSAssertFail();
        return 1;
    }
}

BOOL AQ_StorageUpdaterForPacakageItem::IsCashItemOperation() const
{
    return m_Update.m_byOperation == 24;
}

bool AQ_StorageUpdaterForPacakageItem::Execute()
{
    CClassTrigger<AQ_StorageUpdaterForPacakageItem> trigger(this);
    trigger.m_pfnTrigger2 = &AQ_StorageUpdaterForPacakageItem::OnQueryRow;
    PackageItemQuery query;
    memset(&query, 0, sizeof(query));
    if (!g_pShardDB)
        BSAssertFail();
    query.m_pSession = g_pShardDB->GetSession();
    query.m_pTrigger = &trigger;
    query.m_nSession = 0;
    query.m_bNoRow = 1;
    // The statement is used as the format of the query.
    if (query.ExecuteFormat(m_strQuery.c_str()) < 0)
    {
        LogPrintf(0x2000000, "_STRG_ADD_PACKAGEITEM Failed (%d)", 2940);
        return false;
    }
    if (IsCashItemOperation() != 1)
        return true;

    CGObjPC* pOwner = m_Update.m_pPC2;
    int nLine;
    if (!pOwner)
    {
        nLine = 2950;
        goto LogFailure;
    }
    if (m_vecItems.size() == 0)
    {
        nLine = 2958;
        goto LogFailure;
    }
    for (RowVector::iterator it = m_vecItems.begin(); it != m_vecItems.end(); ++it)
    {
        PACKAGE_ITEM_ROW* pRow = *it;
        CGItem* pItem = pOwner->m_Inventory.GetItem((int)pRow->dwSlot);
        if (!pItem)
        {
            nLine = 2977;
            goto LogFailure;
        }
        if (pItem->IsRentItem() != 1)
            continue;
        if (!pItem->GetRecord()->SetRentItemDBID(pRow->nValue))
        {
            LogPrintf(0x2000000, "AQ_StorageUpdater::DoWork() Failed!! - Line: %d", 2987);
            BSAssertFail();
            return false;
        }
        if (BuildRentInfo(pItem) == 1)
        {
            if (!DoWorkAddRentInfo())
                return false;
        }
        else
        {
            LogPrintf(0x2000000, "AQ_StorageUpdater::DoWork() Failed!! - Line: %d", 3003);
            BSAssertFail();
        }
    }
    return true;

LogFailure:
    LogPrintf(0x2000000, PACKAGE_DOWORK_FAILED, nLine);
    BSAssertFail();
    return false;
}

BOOL AQ_StorageUpdaterForPacakageItem::BuildRentInfo(CGItem* pItem)
{
    char szSql[STORAGE_SQL_SIZE];

    if (AQ_FormatRentInfo(szSql, pItem))
    {
        BSAssertFail();
        return FALSE;
    }
    m_strRentQuery.assign(szSql, strlen(szSql));
    return m_strRentQuery.size() != 0;
}

bool AQ_StorageUpdaterForPacakageItem::DoWorkAddRentInfo()
{
    if (!m_strRentQuery.size())
        BSAssertFail();
    return AQ_ExecRentInfo(m_strRentQuery, "AQ_StorageUpdaterForPacakageItem::DoWork_AddRentInfo",
                           3165);
}

bool AQ_StorageUpdaterForPacakageItem::OnComplete()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    CGObjChar* pOwner = CGame::FindObjectByID(m_dwOwnerID);
    m_Update.m_pPC = pPC;
    m_Update.m_pPC2 = (CGObjPC*)pOwner;
    if (pPC)
    {
        pPC->OnAsyncQueryResult((DWORD_PTR)this, TRUE);
        return true;
    }
    const RefPrice& price = m_Update.GetPrice();
    DWORD dwMask = price.dwMask;
    RefPrice::GetCurrencyTypeTable();
    if (dwMask & 8)
    {
        if (price.aCost[3] >= 0x7FFFFFFF)
            BSAssertFail();
        if (!g_pGuildManager)
            BSAssertFail();
        g_pGuildManager->SendGatheredSPChange(6, m_Update.m_dwGuildID, m_dwJID, -(int)price.aCost[3]);
    }
    return true;
}

bool AQ_StorageUpdaterForPacakageItem::OnFail()
{
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        pPC->OnAsyncQueryResult((DWORD_PTR)this, FALSE);
    return true;
}

void AQ_StorageUpdaterForPacakageItem::OnPost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(1);
}

void AQ_StorageUpdaterForPacakageItem::OnUnpost()
{
    if (!m_dwJID)
        BSAssertFail();
    CGObjPC* pPC = CGame::FindPCByJID(m_dwJID);
    if (pPC)
        ((CGObjChar*)pPC)->SetAsyncQueryPending(0);
}
