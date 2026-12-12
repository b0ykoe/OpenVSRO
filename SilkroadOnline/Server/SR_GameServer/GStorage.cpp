#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/GObjPC.h"              // CGObjPC::RemoveItemParamEntries

#include <new>

#include "BSLib/BSDebug.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/GStorageOPPool.h"

#include <string.h>
#include <strsafe.h>
#include "ServerFramework/LogQueue.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/Game.h"

// sub_485E50 (object in esi; GObj.cpp, declared in OpenMarket.h): CGame::RemoveObject.

static const char s_szStorageFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GStorage.cpp";

static const char* const GSTORAGE_FILE =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GStorage.cpp";

// ---------------------------------------------------------------------------------------------
// CGStorage: the calls into the operation object (GStorage.cpp).

// The operation object of the storage type; an unknown type is logged with the owner's name
// (the caller asserts).
CGStorageOP* CGStorage::FindOP(const char* pszFunc, int nLine)
{
    CGStorageOP* pOP = CGStorageOP::GetByType(GetType());
    if (!pOP)
    {
        CGObj* pOwner = GetOwner();
        LogPrintf(0x2000001, "## %s %s %d ## CharName[%s] / StorageType[%d]", GSTORAGE_FILE,
                  pszFunc, nLine, pOwner ? pOwner->GetCharName() : "(*unknown*)",
                  GetType());
    }
    return pOP;
}

// The common start of the calls: the owner is asserted (return vNoOwner), an unknown storage
// type is logged and asserted (return vNoOP). Void functions pass nothing for both.
#define GSTORAGE_DISPATCH(pszFunc, nLine, vNoOwner, vNoOP)                                  \
    if (!GetOwner())                                                                        \
    {                                                                                       \
        BSAssertFail();                                                                     \
        return vNoOwner;                                                                    \
    }                                                                                       \
    CGStorageOP* pOP = FindOP(pszFunc, nLine);                                              \
    if (!pOP)                                                                               \
    {                                                                                       \
        BSAssertFail();                                                                     \
        return vNoOP;                                                                       \
    }

// The owner and the items of a storage with an unknown type (sub_4B8AD0 / sub_4B8C30).
void CGStorage::DumpToFatalLog(int nFirst, int nEnd)
{
    char szText[0x200];
    memset(szText, 0, sizeof(szText));
    CGObj* pOwner = GetOwner();
    StringCchPrintfA(szText, 0x200, "PC CharName : %s",
                     pOwner ? pOwner->GetCharName() : "(*unknown*)");
    FatalLog_AppendLine(szText);
    for (int i = nFirst; i < nEnd; ++i)
    {
        CGItem* pItem = GetItem(i);
        if (!pItem)
            continue;
        char szItem[0x200];
        memset(szItem, 0, sizeof(szItem));
        StringCchPrintfA(szItem, 0x200, "PC Inventory : [slot:%d] %s, %d", i,
                         GObj_Cast(pItem)->GetCodeName(), pItem->GetRecord()->Data);
        FatalLog_AppendLine(szItem);
    }
}

CGStorage::CGStorage()
{
    m_pOwner = NULL;
    m_nType = -1;
    m_nCapacity = 0;
    m_nSize = 0;
}

CGStorage::~CGStorage()
{
    Clear();
}

void CGStorage::Clear()
{
    for (GItemVector::iterator it = m_vecItem.begin(); it != m_vecItem.end(); ++it)
    {
        if (*it)
            GetSingleton_CGame()->RemoveObject(GObj_Cast(*it));
    }
    m_vecItem.clear();
    m_pOwner = NULL;
    m_nType = -1;
    m_nCapacity = 0;
    m_nSize = 0;
}

int CGStorage::Init(int nAvailable, int nCapacity, int nType, CGObjChar* pOwner,
                    CDBRecordList* pItems, void* pInitData, CDBRecordList* pRentInfos,
                    PCDATA_ITEM_ENTRY* pEntry)
{
    if (m_nSize)
        BSAssertFail();
    if (!pItems)
        BSAssertFail();
    if (!pOwner)
        BSAssertFail();
    if (m_nType != -1)
        BSAssertFail();
    m_nType = nType;
    m_pOwner = pOwner;
    m_nCapacity = nCapacity;
    m_nSize = (nAvailable > nCapacity) ? nCapacity : nAvailable;
    if (!nCapacity || !m_nSize)
        return 1;

    CGObj* pOwnerObj = GObj_Cast(pOwner);
    if (pOwnerObj->IsPC() && pItems->size() > (DWORD)m_nSize)
    {
        // -1 also without an entry (the binary reads pEntry here without a NULL test).
        int nUsed = pEntry && pEntry->vecValue.size() ? (int)pEntry->vecValue.size() : -1;
        LogPrintf(0x2000001,
                  "OBJDBID[%I64d] (Item RowCnt:%d / Available size:%d / Used Slot size:%d)",
                  pOwnerObj->GetID64(), (int)pItems->size(), m_nSize, nUsed);
        BSAssertFail();
        m_nSize = 0;
        return 0;
    }

    if (pEntry && (int)pEntry->vecValue.size() != (int)pItems->size())
    {
        BSAssertFail();
        // The low DWORD of the 64-bit ID goes to %d.
        LogPrintf(0x2000001, "Invalid Inventory Information! OBJDBID[%d] Slot[%d] Item[%d]",
                  (int)pOwnerObj->GetID64(), (int)pEntry->vecValue.size(), (int)pItems->size());
    }

    m_vecItem.resize(m_nCapacity);
    for (GItemVector::iterator itSlot = m_vecItem.begin(); itSlot != m_vecItem.end(); ++itSlot)
        *itSlot = NULL;

    int nIndex = 0;
    CDBRecordList::iterator it = pItems->begin();
    while (it != pItems->end())
    {
        int nSlot = pEntry ? (int)pEntry->vecValue[nIndex] : nIndex;
        CDBRecord* pRecord = *it;
        if (pOwnerObj->IsPC() && m_nCapacity <= nSlot)
        {
            LogPrintf(0x2000001, "[%s] have items over their Inventory Size",
                      pOwnerObj->GetCharName());
            return 0;
        }

        GOBJ_POSITION pos;
        DWORD dwPlace = *(DWORD*)GObj_Cast(m_pOwner)->GetWorldID(&pos);
        CGItem* pItem = (CGItem*)CGObjFactory::CreateNPC(dwPlace, pRecord, NULL, pInitData, 1);
        if (!pItem)
            return 0;

        CGObj* pObj = GObj_Cast(pItem);
        if (pObj->IsExpendables() && !pObj->IsGold())
        {
            if (!pItem->GetStockCount())
            {
                LogPrintf(0x2000000,
                          "Stockable Item count is 0!! [StorageType: %d, Slot: %d, CodeName: %s]",
                          m_nType, nSlot, pObj->GetCodeName());
                pItem->SetStockCount(1);
            }
            else if (pItem->GetStockCount() > pItem->GetMaxStack())
            {
                LogPrintf(0x2000000,
                          "Stoackable Item count is exceeded maximum count! [StorageType: %d, "
                          "Slot: %d, Count: %d, CodeName: %s]",
                          m_nType, nSlot, pItem->GetStockCount(), pObj->GetCodeName());
                pItem->SetStockCount(pItem->GetMaxStack());
            }
        }
        if (!AttachRentInfo(pRentInfos, pItem))
            return 0;

        it = pItems->erase(it);
        pItem->SetOwner(GObj_Cast(pOwner));
        m_vecItem.at(nSlot) = pItem;
        ++nIndex;
    }
    if (pEntry)
        pEntry->vecValue.clear();
    return 1;
}

BOOL CGStorage::AttachRentInfo(CDBRecordList* pRentInfos, CGItem* pItem)
{
    __int64 nID64 = GObj_Cast(pItem)->GetID64();
    if (!pRentInfos)
        return TRUE;
    for (CDBRecordList::iterator it = pRentInfos->begin(); it != pRentInfos->end(); ++it)
    {
        CInstanceRentItemInfo* pRentInfo = (CInstanceRentItemInfo*)*it;
        if (!pRentInfo || nID64 != pRentInfo->nItemDBID)
            continue;
        if (!pItem->AttachRentInfo(pRentInfo))
        {
            BSAssertFail();
            return FALSE;
        }
        pRentInfos->erase(it);
        return TRUE;
    }
    return TRUE;
}

BOOL CGStorage::CheckType(BYTE byType, BYTE byKind)
{
    switch (byType)
    {
    case 0:
    case 1:
    case 16:
        return byKind != 2;
    case 9:
    case 20:
        return TRUE;
    default:
        return FALSE;
    }
}

void CGStorage::CollectUpdateQueries(StringList* pQueries)
{
    if (m_nType == 1 || !m_pOwner || m_nType == -1)
        return;
    for (int i = 0; i < m_nSize; ++i)
    {
        CGItem* pItem = m_vecItem.at(i);
        if (!pItem)
            continue;
        CInstanceItem* pRecord = pItem->GetRecord();
        if (!pRecord->ID64)
            continue;
        pRecord->m_qwDirty &= ~(unsigned __int64)1;
        pRecord->m_qwDirty &= ~(unsigned __int64)2;
        std::string strQuery;
        pRecord->BuildUpdate(strQuery, 2);                              // sub_9742D0
        if (strQuery.size())
            pQueries->push_back(strQuery);
    }
}

BOOL CGStorage::IsMovableItem(CGItem* pItem)
{
    if (!pItem)
        return FALSE;
    CInstanceItem* pRecord = pItem->GetRecord();
    if (!pRecord->ID64)
        return FALSE;
    // CGItem +0x15C (slot 322)
    if (pItem->m_dwItemLock == 1)
        return FALSE;
    CGObj* pObj = GObj_Cast(pItem);
    if (pObj->IsQuest_n_EventItem() == 1)
        return FALSE;
    if (pObj->IsCashItem() == 1)
        return FALSE;
    if (!pObj->CanDropFlag2())
        return FALSE;
    if (pObj->IsContainerItem() == 1)
        return FALSE;
    const RefObjCommon* pRef = pRecord->m_pRefObj;
    if (RefObj_IsEquipOfCountry(pRef, 2) == 1)
        return FALSE;
    if (RefObj_IsEquipOfCountry(pRef, 6) == 1)
        return FALSE;
    return TRUE;
}

BOOL CGStorage::SetSize(BYTE bySize)
{
    int nSize = bySize;
    BOOL bResize = (m_nCapacity <= nSize);
    if (m_nCapacity < nSize)
        m_nCapacity = nSize;
    m_nSize = nSize;
    if (bResize)
        m_vecItem.resize(nSize);
    return TRUE;
}

void CGStorage::Clear2()
{
    for (GItemVector::iterator it = m_vecItem.begin(); it != m_vecItem.end(); ++it)
    {
        if (*it)
            GetSingleton_CGame()->RemoveObject(GObj_Cast(*it));
    }
    m_vecItem.clear();
    m_pOwner = NULL;
    m_nCapacity = 0;
    m_nSize = 0;
    m_nType = -1;
}

CGStorageOP* CGStorage::GetOP(const char* pszFunction, int nLine)
{
    if (!m_pOwner)
    {
        BSAssertFail();
        return NULL;
    }
    CGStorageOP* pOP = CGStorageOP::GetByType(m_nType);
    if (!pOP)
    {
        const char* pszName = m_pOwner ? GObj_Cast(m_pOwner)->GetCharName() : "(*unknown*)";
        LogPrintf(0x2000001, "## %s %s %d ## CharName[%s] / StorageType[%d]", s_szStorageFile,
                  pszFunction, nLine, pszName, m_nType);
        BSAssertFail();
        return NULL;
    }
    return pOP;
}

BOOL CGStorage::SetItem(int nSlot, CGItem* pItem)
{
    CGStorageOP* pOP = GetOP("CGStorage::SetItem", 622);
    if (!pOP)
        return FALSE;
    return pOP->SetItem(this, nSlot, pItem);
}

CGItem* CGStorage::PopItem(int nSlot)
{
    CGStorageOP* pOP = GetOP("CGStorage::PopItem", 656);
    if (!pOP)
        return NULL;
    return pOP->PopItem(this, nSlot);
}

BOOL CGStorage::MoveItem(int nFrom, int nTo)
{
    CGStorageOP* pOP = GetOP("CGStorage::MoveItem", 690);
    if (!pOP)
        return FALSE;
    return pOP->MoveItem(this, nFrom, nTo);
}

CGItem* CGStorage::GetItem(int nSlot)
{
    CGStorageOP* pOP = GetOP("CGStorage::GetItem", 724);
    if (!pOP)
        return NULL;
    return pOP->GetItem(this, nSlot);
}

CGItem* CGStorage::SplitItemTo(int nFrom, int nTo, int nCount)
{
    CGStorageOP* pOP = GetOP("CGStorage::SplitItemTo", 758);
    if (!pOP)
        return NULL;
    return pOP->SplitItemTo(this, nFrom, nTo, nCount);
}

// ---------------------------------------------------------------------------------------------
// The entry points of the other parts

void CGStorage::Construct()
{
    new (this) CGStorage;
}

void CGStorage::Destruct()
{
    this->~CGStorage();
}



// The row limit is both the available size and the capacity (eax / ecx of sub_4A30E0).
int CGStorage::LoadItems(int nRowLimit, int nType, DWORD_PTR dwOwner, CDBRecordList* pItems,
                         INT_PTR nArg5,
                         INT_PTR nArg6, PCDATA_ITEM_ENTRY* pEntry)
{
    return Init(nRowLimit, nRowLimit, nType, (CGObjChar*)dwOwner, pItems,
                          (void*)nArg5, (CDBRecordList*)nArg6, pEntry);
}





BOOL CGStorage::PutItem(int nSlot, CGItem* pItem)
{
    return SetItem(nSlot, pItem);
}

// sub_4B80F0
BOOL CGStorage::SwapItem(int nSlot1, int nSlot2)
{
    GSTORAGE_DISPATCH("CGStorage::SwapItem", 792, 0, 0);
    return pOP->SwapItem(this, nSlot1, nSlot2);
}

// sub_4B8170
void CGStorage::RemoveItem(int nSlot)
{
    GSTORAGE_DISPATCH("CGStorage::RemoveItem", 826, , );
    pOP->RemoveItem(this, nSlot);
}

// sub_4B81E0
void CGStorage::RemoveItemByUpdate(STORAGE_UPDATE* pUpdate, int nIndex)
{
    GSTORAGE_DISPATCH("CGStorage::RemoveItem", 860, , );
    pOP->RemoveItemByUpdate(this, pUpdate, nIndex);
}

// sub_4B8260
BYTE CGStorage::FindFirstEmptySlot(int nFirst)
{
    GSTORAGE_DISPATCH("CGStorage::FindFirstEmptySlot", 894, 0, 0xFF);
    return pOP->FindFirstEmptySlot(this, nFirst);
}

// sub_4B82E0
BYTE CGStorage::FindTotalEmptySlot(int nFirst)
{
    GSTORAGE_DISPATCH("CGStorage::FindTotalEmptySlot", 928, 0, 0);
    return pOP->FindTotalEmptySlot(this, nFirst);
}

// sub_4B8350
CGItem* CGStorage::FindSameItem(CGItem* pItem, int nFirst, BYTE* pbySlot)
{
    GSTORAGE_DISPATCH("CGStorage::FindSameItem", 962, NULL, NULL);
    return pOP->FindSameItem(this, 1, pItem, nFirst, pbySlot);
}

// sub_4B83D0
CGItem* CGStorage::FindItemHasSameTID(BOOL bInDB, int nFirst, int nEnd, WORD wTypeID, BYTE* pbySlot)
{
    GSTORAGE_DISPATCH("CGStorage::FindItemHasSameTID", 996, NULL, NULL);
    return pOP->FindItemHasSameTID(this, bInDB, nFirst, nEnd, wTypeID, pbySlot);
}

// sub_4B8460
CGItem* CGStorage::FindItemHasSameRefObj(int nFirst, int nEnd, RefObjCommon* pRefObj, BYTE* pbySlot)
{
    GSTORAGE_DISPATCH("CGStorage::FindItemHasSameRefObj", 1030, NULL, NULL);
    return pOP->FindItemHasSameRefObj(this, 1, nFirst, nEnd, pRefObj, pbySlot);
}

// sub_4B84F0
BYTE CGStorage::FindItemSlotFrom(CGItem* pItem, int nFirst)
{
    GSTORAGE_DISPATCH("CGStorage::FindItemSlot", 1064, 0, 0xFF);
    return pOP->FindItemSlotFrom(this, pItem, nFirst);
}

// sub_4B8570
BYTE CGStorage::FindItemSlot(CGItem* pItem)
{
    GSTORAGE_DISPATCH("CGStorage::FindItemSlot", 1099, 0, 0xFF);
    return pOP->FindItemSlot(this, pItem);
}

// sub_4B85F0
CGItem* CGStorage::FindItemByDBID(__int64 nID64)
{
    GSTORAGE_DISPATCH("CGStorage::FindItemByDBID", 1135, NULL, NULL);
    return pOP->FindItemByDBID(this, nID64);
}

// sub_4B8670
int CGStorage::CountCanBeMerged(int nSlot, CGItem* pItem)
{
    GSTORAGE_DISPATCH("CGStorage::CountCanBeMerged", 1255, 0, 0);
    return pOP->CountCanBeMerged(this, nSlot, pItem);
}

// sub_4B86F0
int CGStorage::CountItemsHasSameRefObj(BOOL bInDB, int nFirst, int nEnd, RefObjCommon* pRefObj)
{
    GSTORAGE_DISPATCH("CGStorage::CountItemsHasSameRefObj", 1289, 0, 0);
    return pOP->CountItemsHasSameRefObj(this, bInDB, nFirst, nEnd, pRefObj);
}

// sub_4B8770
int CGStorage::CountItem(int nFirst, int nEnd, int nOccupied)
{
    GSTORAGE_DISPATCH("CGStorage::CountItem", 1360, 0, 0);
    return pOP->CountItem(this, nFirst, nEnd, nOccupied);
}

// sub_4B87F0: the storage's own CountItem, not slot 23 of the operation.
int CGStorage::CountEmptySlot(int nFirst, int nEnd)
{
    GSTORAGE_DISPATCH("CGStorage::CountEmptySlot", 1394, 0, 0);
    return CountItem(nFirst, nEnd, 0);
}

// sub_4B8870
CGItem* CGStorage::GetFirstItem(int nEnd, BYTE* pbySlot)
{
    GSTORAGE_DISPATCH("CGStorage::GetFirstItem", 1424, NULL, NULL);
    return pOP->GetFirstItem(this, 0, nEnd, pbySlot);
}

// sub_4B88F0
BYTE CGStorage::RandomSelectNonEmptySlotForDeathPenalty(DWORD dwArg)
{
    GSTORAGE_DISPATCH("CGStorage::RandomSelectNonEmptySlotForDeathPenalty", 1458, 0, 0xFF);
    return pOP->RandomSelectNonEmptySlotForDeathPenalty(this, dwArg);
}

// sub_4B8970
BOOL CGStorage::ItemExists(int nFirst)
{
    GSTORAGE_DISPATCH("CGStorage::ItemExists", 1492, 0, 0xFF);
    return pOP->ItemExists(this, nFirst);
}

// sub_4B89F0
BOOL CGStorage::CanStoreThisItem(CGItem* pItem)
{
    GSTORAGE_DISPATCH("CGStorage::CanStoreThisItem", 1526, 0, 0);
    return pOP->CanStoreThisItem(this, pItem);
}

// sub_4B8A60
void CGStorage::MakeAllItemOfflined()
{
    GSTORAGE_DISPATCH("CGStorage::MakeAllItemOfflined", 1560, , );
    pOP->MakeAllItemOfflined(this);
}

// sub_4B8AD0
void CGStorage::WriteToStream(CByteStream* pStream, int nMode)
{
    if (!GetOwner())
    {
        BSAssertFail();
        return;
    }
    CGStorageOP* pOP = CGStorageOP::GetByType(GetType());
    if (!pOP)
    {
        DumpToFatalLog(0, m_nSize);
        return;
    }
    pOP->WriteToStream(this, pStream, nMode);
}

// sub_4B8C30
void CGStorage::WriteRangeToPCData(int nFirst, int nEnd)
{
    if (!GetOwner())
    {
        BSAssertFail();
        return;
    }
    CGStorageOP* pOP = CGStorageOP::GetByType(GetType());
    if (!pOP)
    {
        DumpToFatalLog(nFirst, nEnd);
        return;
    }
    pOP->WriteRangeToStream(this, nFirst, nEnd, &g_PCDataStream, 1);
}

// sub_4B8D90
void CGStorage::RefreshEquipParamEntryForPC(DWORD dwArg)
{
    GSTORAGE_DISPATCH("CGStorage::RefreshEquipParamEntryForPC", 1675, , );
    pOP->RefreshEquipParamEntryForPC(this, dwArg);
}

// sub_4B8E00
void CGStorage::RefreshEngagedCOSItem(std::vector<CharData>* pvecData)
{
    GSTORAGE_DISPATCH("CGStorage::RefreshEngagedCOSItem", 1709, , );
    pOP->RefreshEngagedCOSItem(this, pvecData);
}

// sub_4B8E70
BOOL CGStorage::CheckEquipsetIntegrity()
{
    GSTORAGE_DISPATCH("CGStorage::CheckEquipsetIntegrity", 1743, 0, 0);
    return pOP->CheckEquipsetIntegrity(this);
}

// sub_4B8EE0
BOOL CGStorage::CheckAvatarsetIntegrity()
{
    GSTORAGE_DISPATCH("CGStorage::CheckAvatarsetIntegrity", 1777, 0, 0);
    return pOP->CheckAvatarsetIntegrity(this);
}

// sub_4B8F50
void CGStorage::ProtectItemsFromPenaltyDrop(int nProtect)
{
    GSTORAGE_DISPATCH("CGStorage::ProtectItemsFromPenaltyDrop", 1811, , );
    pOP->ProtectItemsFromPenaltyDrop(this, nProtect);
}

// sub_4B8FC0
BOOL CGStorage::InsertItemWithCreatedItemInDataBase(DWORD dwArg, __int64 nID64, __int64 nSerial,
                                                    int nRefItemID, BYTE bySlot, int nData)
{
    GSTORAGE_DISPATCH("CGStorage::InsertItemWithCreatedItemInDataBase", 1847, 0, 0);
    return pOP->InsertItemWithCreatedItemInDataBase(this, dwArg, nID64, nSerial, nRefItemID, 
                                                    bySlot, nData, 0, 0, 0, 0, NULL);
}

// sub_4B9060
void CGStorage::CheckRentalItemValidity()
{
    GSTORAGE_DISPATCH("CGStorage::CheckRentalItemValidity", 1882, , );
    pOP->CheckRentalItemValidity(this);
}

// sub_4B90D0
void CGStorage::ApplySetItemOptLevel2ThisGroup(DWORD_PTR dwArg1, DWORD dwArg2)
{
    GSTORAGE_DISPATCH("CGStorage::ApplySetItemOptLevel2ThisGroup", 1918, , );
    pOP->ApplySetItemOptLevel2ThisGroup(this, dwArg1, dwArg2);
}

// sub_4B9150
BOOL CGStorage::PushItem(DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    GSTORAGE_DISPATCH("CGStorage::PushItem", 1954, 0, 0);
    return pOP->PushItem(this, dwArg1, dwArg2);
}

// sub_4B91D0
CGItem* CGStorage::PopItemByUpdate(INT_PTR nSlot)
{
    GSTORAGE_DISPATCH("CGStorage::PopItem", 1988, NULL, NULL);
    return pOP->PopItemByUpdate(this, nSlot);
}

// sub_4B9240
BOOL CGStorage::AttachLinkedStorageToItem(DWORD_PTR dwArg)
{
    GSTORAGE_DISPATCH("CGStorage::AttachLinkedStorageToItem", 2022, 0, 0);
    return pOP->AttachLinkedStorageToItem(this, dwArg);
}

// sub_4B92B0
BOOL CGStorage::CanPushItem(DWORD_PTR dwArg)
{
    GSTORAGE_DISPATCH("CGStorage::CanPushItem", 2056, 0, 0);
    return pOP->CanPushItem(this, dwArg);
}

// sub_4B9320
BYTE CGStorage::GetLatestAvailableSlot()
{
    GSTORAGE_DISPATCH("CGStorage::GetLatestAvailableSlot", 2090, 0, 0xFF);
    return pOP->GetLatestAvailableSlot(this);
}

// sub_4B93A0
void CGStorage::UpdateRentItemInEquipSlot()
{
    GSTORAGE_DISPATCH("CGStorage::UpdateRentItemInEquipSlot", 2121, , );
    pOP->UpdateRentItemInEquipSlot(this);
}

// ---------------------------------------------------------------------------------------------
// The loops CGPCInventoryOP (slots 0 .. 12) and CGAvatarInventoryOP (slots 0 .. 4) share (inlined
// into both operation classes).

// Slot 31 (CGPCInventoryOP 0x4BB3E0: equipment; CGAvatarInventoryOP 0x4BBCD0: item slots 277 or
// 284): with nMode 1 the entries of the items leave the parameter keeper first; the items for
// which sub_492680 is 1 are attached to the owner again.
void CGStorage::RefreshEquipParamEntry(DWORD dwMode, int nSlots, bool bAvatar)
{
    CGObj* pOwner = GetOwner();
    if (!pOwner)
        return;
    std::vector<CGItem*>& vecSlots = GetSlots();
    for (int i = 0; i < nSlots; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (!pItem)
            continue;
        CGObj* pObj = GObj_Cast(pItem);
        if (bAvatar ? !(pObj->IsAvatarItem() || pObj->IsDevilSpirit()) : !pObj->IsEquip())
            continue;
        if (dwMode == 1)
            static_cast<CGObjPC*>(pOwner)->RemoveItemParamEntries(pItem, 0);
        if (pItem->GetRentState() == 1)
            pItem->ApplyEquipToOwner(pOwner);
    }
}

// Slot 43 (CGPCInventoryOP 0x4BB730, CGAvatarInventoryOP 0x4BBE60): an equipped rent item whose
// state (+1E0) leaves 1 is taken off the parameter keeper and gets the new state; the owner is
// refreshed (slots 314 and 334) when one changed.
void CGStorage::UpdateRentItems(int nSlots)
{
    CGObj* pOwner = GetOwner();
    BOOL bChanged = 0;
    if (!pOwner)
        return;
    std::vector<CGItem*>& vecSlots = GetSlots();
    for (int i = 0; i < nSlots; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (!pItem || GObj_Cast(pItem)->IsEquip() != 1)
            continue;
        int nState = pItem->GetRentState();
        if (((CGItemEquip*)pItem)->m_dwRentState == 1 && nState != 1)
        {
            bChanged = 1;
            static_cast<CGObjPC*>(pOwner)->RemoveItemParamEntries(pItem, 1);
            ((CGItemEquip*)pItem)->m_dwRentState = nState;
        }
    }
    if (bChanged == 1)
    {
        ((CGObjChar*)pOwner)->UpdateSpeed();
        ((CGObjChar*)pOwner)->SendCharStats();
    }
}

// Slot 39 (CGPCInventoryOP 0x4BB580 from the bag slot 13, CGChestOP 0x4BBF50 from slot 0): the
// storage items (TypeID 3-2-3-1) from nFirst on hand their entries to the PCData; 0 when one
// fails, 0 (asserted) when the storage has fewer than nFirst slots.
BOOL CGStorage::AttachLinkedStorages(PCData* pData, int nFirst)
{
    int nCount = m_nSize;
    if (nCount < nFirst)
    {
        BSAssertFail();
        return 0;
    }
    std::vector<CGItem*>& vecSlots = GetSlots();
    for (int i = nFirst; i < nCount; ++i)
    {
        if (!vecSlots.at(i))
            continue;
        WORD wTypeID;
        if (RefTypeID_Is(*GObj_Cast(vecSlots.at(i))->GetTID(&wTypeID), 0, 3, 2, 3, 1) &&
            !pData->ApplyItemEntry(vecSlots.at(i)))
            return 0;
    }
    return 1;
}
