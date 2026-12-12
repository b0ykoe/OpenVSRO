#include "SR_GameServer/GStorageOP.h"

#include <string.h>
#include <strsafe.h>

#include "BSLib/BSDebug.h"
#include "ServerFramework/LogQueue.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/ReferenceData.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/PCClientConfig.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObj.h"

// Provided by GS19 (GObj.cpp sub_485E50, object in esi): CGame::RemoveObject.

static const char* const GSTORAGEOP_FILE =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GStorageOP.cpp";

void CGStorageOP::LogIllegal(const char* pszFunc, int nLine)
{
    LogPrintf(0x2000001, "## Illegal Function Entered!## %s, %s, %d ", GSTORAGEOP_FILE, pszFunc,
              nLine);
    BSAssertFail();
}

// sub_4BC070
BOOL CGStorageOP::CanStoreNonSpecialty(CGItem* pItem)
{
    return GObj_Cast(pItem)->IsSpecialty() == 0;
}

void CGStorageOP::LogIntegrity(const char* pszFormat, const char* pszItem, int nSlot,
                               CGObj* pOwner)
{
    LogPrintf(0x2000000, pszFormat, pOwner->GetCharName(), nSlot, pszItem);
}

CChunkAllocatorST<CGStorageOP> CGStorageOP::s_Pool(NULL, 0, 500, "CGStorageOP");

// CGStorageOP::vf01 (0x4B9BE0)
BOOL CGStorageOP::SetItem(CGStorage* pStorage, int nSlot, CGItem* pItem)
{
    if (!pItem || nSlot < 0 || nSlot >= pStorage->m_nSize ||
        GetItem(pStorage, nSlot))
        return 0;
    CGObj* pOwner = pStorage->GetOwner();
    if (!pOwner)
        BSAssertFail();
    pItem->SetOwner(pOwner);
    pStorage->GetSlots().at(nSlot) = pItem;
    return 1;
}

// CGStorageOP::vf03 (0x4B9B50)
CGItem* CGStorageOP::PopItem(CGStorage* pStorage, int nSlot)
{
    if (nSlot < 0 || nSlot >= pStorage->m_nSize)
        return NULL;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    CGItem* pItem = vecSlots.at(nSlot);
    vecSlots.at(nSlot) = NULL;
    return pItem;
}

// CGStorageOP::vf04 (0x4B9AC0)
BOOL CGStorageOP::MoveItem(CGStorage* pStorage, int nFrom, int nTo)
{
    int nCount = pStorage->m_nSize;
    if (nFrom < 0 || nFrom >= nCount || nTo < 0 || nTo >= nCount)
        return 0;
    CGItem* pFrom = GetItem(pStorage, nFrom);
    CGItem* pTo = GetItem(pStorage, nTo);
    if (!pFrom || pTo)
        return 0;
    CGItem* pItem = PopItem(pStorage, nFrom);
    pStorage->GetSlots().at(nTo) = pItem;
    return 1;
}

// CGStorageOP::vf05 (0x4B9BA0)
CGItem* CGStorageOP::GetItem(CGStorage* pStorage, int nSlot)
{
    if (nSlot < 0 || nSlot >= pStorage->m_nSize)
        return NULL;
    return pStorage->GetSlots().at(nSlot);
}

// CGStorageOP::vf06 (0x4B9C60)
CGItem* CGStorageOP::SplitItemTo(CGStorage* pStorage, int nFrom, int nTo, int nCount)
{
    int nSlots = pStorage->m_nSize;
    if (nFrom < 0 || nFrom >= nSlots || nTo < 0 || nTo >= nSlots)
        return NULL;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    CGItem* pItem = vecSlots.at(nFrom);
    if (!pItem)
        return NULL;
    if (vecSlots.at(nTo) || !GObj_Cast(pItem)->IsExpendables())
        return NULL;
    if (nCount >= pItem->GetStockCount())
    {
        BSAssertFail();
        return NULL;
    }
    CGItem* pNew = pItem->SplitStack(nCount);
    if (!pNew)
        return NULL;
    GObj_Cast(pNew)->SetID64(0);
    pNew->SetOwner(pStorage->GetOwner());
    vecSlots.at(nTo) = pNew;
    return pNew;
}

// CGStorageOP::vf07 (0x4B9DB0)
BOOL CGStorageOP::SwapItem(CGStorage* pStorage, int nSlot1, int nSlot2)
{
    int nCount = pStorage->m_nSize;
    if (nSlot1 < 0 || nSlot1 >= nCount || nSlot2 < 0 || nSlot2 >= nCount)
        return 0;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    CGItem* pItem1 = vecSlots.at(nSlot1);
    CGItem* pItem2 = vecSlots.at(nSlot2);
    if (!pItem1 || !pItem2)
        return 0;
    vecSlots.at(nSlot1) = pItem2;
    vecSlots.at(nSlot2) = pItem1;
    return 1;
}

// CGStorageOP::vf08 (0x4B9E40)
void CGStorageOP::RemoveItemByUpdate(CGStorage* pStorage, STORAGE_UPDATE* pUpdate, int nIndex)
{
    BYTE* pbyUpdate = (BYTE*)pUpdate;
    CGObj* pOwner = pStorage->GetOwner();
    if ((pOwner->IsPC() || pOwner->IsCOS()) &&
        CGStorage::CheckType(pUpdate->m_byOperation, pUpdate->m_byMoveType))
    {
        pUpdate->m_nItemSerial = 0;
        int nSlot = pbyUpdate[3 + nIndex];
        if (nSlot >= 0 && nSlot < pStorage->m_nSize)
        {
            CGItem* pItem = GetItem(pStorage, nSlot);
            if (pItem)
                pUpdate->m_nItemSerial = pItem->GetSerial();
        }
        GetSingleton_CLogBuilder()->LogStorageUpdate(pUpdate);
    }
    RemoveItem(pStorage, pbyUpdate[3 + nIndex]);
}

// CGStorageOP::vf09 (0x4B9EF0)
void CGStorageOP::RemoveItem(CGStorage* pStorage, int nSlot)
{
    if (nSlot >= 0 && nSlot < pStorage->m_nSize)
    {
        CGItem* pItem = PopItem(pStorage, nSlot);
        if (pItem)
            GetSingleton_CGame()->RemoveObject(GObj_Cast(pItem));
    }
}

// CGStorageOP::vf10 (0x4B9F20)
BYTE CGStorageOP::FindFirstEmptySlot(CGStorage* pStorage, int nFirst)
{
    int nType = pStorage->GetType();
    if (nType == 0)
    {
        if (nFirst < 13)
            BSAssertFail();
    }
    else if (nType == 5)
    {
        if (nFirst < 0)
            BSAssertFail();
    }
    int nCount = pStorage->m_nSize;
    if (nFirst > nCount)
        return 0xFF;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nCount; ++i)
    {
        if (!vecSlots.at(i))
            return (BYTE)i;
    }
    return 0xFF;
}

// CGStorageOP::vf11 (0x4B9F80)
BYTE CGStorageOP::FindTotalEmptySlot(CGStorage* pStorage, int nFirst)
{
    BYTE byEmpty = 0;
    if (pStorage->GetType() == 0 && nFirst < 13)
        BSAssertFail();
    int nCount = pStorage->m_nSize;
    if (nFirst > nCount)
        return 0xFF;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nCount; ++i)
    {
        if (!vecSlots.at(i))
            ++byEmpty;
    }
    return byEmpty;
}

// CGStorageOP::vf12 (0x4BA5F0)
CGItem* CGStorageOP::FindSameItem(CGStorage* pStorage, BOOL bInDB, CGItem* pItem, int nFirst, 
                                  BYTE* pbySlot)
{
    *pbySlot = 0xFF;
    int nCount = pStorage->m_nSize;
    if (nFirst < 0 || nFirst >= nCount)
        return NULL;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nCount; ++i)
    {
        CGItem* pSlotItem = vecSlots.at(i);
        if (!pSlotItem)
            continue;
        if (bInDB && pSlotItem->GetRecord()->ID64 == 0)
            continue;
        if (!pItem)
            continue;
        if (GObj_Cast(pItem)->GetRefObjID() == GObj_Cast(pSlotItem)->GetRefObjID())
        {
            *pbySlot = (BYTE)i;
            return pSlotItem;
        }
    }
    return NULL;
}

// CGStorageOP::vf13 (0x4BA130)
CGItem* CGStorageOP::FindItemHasSameTID(CGStorage* pStorage, BOOL bInDB, int nFirst, int nEnd, 
                                        WORD wTypeID, BYTE* pbySlot)
{
    if ((wTypeID & 2) || (wTypeID & 0x1C) != 0x0C)
        BSAssertFail();
    *pbySlot = 0xFF;
    if (nFirst < 0 || nEnd > pStorage->m_nSize || nFirst > nEnd)
        return NULL;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nEnd; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (!pItem)
            continue;
        if (bInDB && pItem->GetRecord()->ID64 == 0)
            continue;
        WORD wTID;
        WORD wItemTID = *GObj_Cast(pItem)->GetTID(&wTID);
        // Only the non-zero fields of wTypeID are compared.
        WORD wField = (wTypeID >> 2) & 7;
        if (wField && ((wItemTID >> 2) & 7) != wField)
            continue;
        wField = (wTypeID >> 5) & 3;
        if (wField && ((wItemTID >> 5) & 3) != wField)
            continue;
        wField = (wTypeID >> 7) & 0xF;
        if (wField && ((wItemTID >> 7) & 0xF) != wField)
            continue;
        wField = wTypeID >> 11;
        if (wField && (wItemTID >> 11) != wField)
            continue;
        *pbySlot = (BYTE)i;
        return pItem;
    }
    *pbySlot = 0xFF;
    return NULL;
}

// CGStorageOP::vf14 (0x4BA380)
CGItem* CGStorageOP::FindItemHasSameRefObj(CGStorage* pStorage, BOOL bInDB, int nFirst, 
                                           int nEnd, RefObjCommon* pRefObj, BYTE* pbySlot)
{
    *pbySlot = 0xFF;
    if (!pRefObj)
        return NULL;
    if (nFirst < 0 || nEnd > pStorage->m_nSize || nFirst > nEnd)
        return NULL;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nEnd; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (!pItem)
            continue;
        if (bInDB && pItem->GetRecord()->ID64 == 0)
            continue;
        if (pItem->GetRecord()->m_pRefObj == pRefObj)
        {
            *pbySlot = (BYTE)i;
            return pItem;
        }
    }
    return NULL;
}

// CGStorageOP::vf15 (0x4B9FF0)
BYTE CGStorageOP::FindItemSlot(CGStorage* pStorage, CGItem* pItem)
{
    int nType = pStorage->GetType();
    if (nType == 0)
        return FindItemSlotFrom(pStorage, pItem, 13);
    if ((unsigned int)(nType - 2) <= 2)
        return FindItemSlotFrom(pStorage, pItem, 0);
    return 0;
}

// CGStorageOP::vf16 (0x4BA040)
BYTE CGStorageOP::FindItemSlotFrom(CGStorage* pStorage, CGItem* pItem, int nFirst)
{
    int nCount = pStorage->m_nSize;
    if (nFirst < 0 || nFirst > nCount)
        return 0xFF;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nCount; ++i)
    {
        if (vecSlots.at(i) == pItem)
            return (BYTE)i;
    }
    return 0xFF;
}

// CGStorageOP::vf17 (0x4BA460)
CGItem* CGStorageOP::FindItemByDBIDInRange(CGStorage* pStorage, __int64 nID64, int nFirst,
                                           int nEnd)
{
    int nCount = pStorage->m_nSize;
    if (nFirst < 0 || nFirst > nCount)
        return NULL;
    // The end is clamped twice (the original repeats the clamp).
    int nLast = nEnd;
    if (nLast < nFirst)
        nLast = nFirst;
    else if (nLast >= nCount)
        nLast = nCount;
    if (nLast < nFirst)
        nLast = nFirst;
    else if (nLast >= nCount)
        nLast = nCount;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    CGItem* pItem = NULL;
    for (int i = nFirst; i < nLast; ++i)
    {
        pItem = vecSlots.at(i);
        if (pItem && GObj_Cast(pItem)->GetID64() == nID64)
            break;
    }
    // BUG(GS-550): without a match the item of the last slot of the range is returned.
    return pItem;
}

// CGStorageOP::vf18 (0x4BA420)
CGItem* CGStorageOP::FindItemByDBID(CGStorage* pStorage, __int64 nID64)
{
    int nType = pStorage->GetType();
    int nFirst;
    if (nType == 0)
        nFirst = 13;
    else if ((unsigned int)(nType - 2) <= 2)
        nFirst = 0;
    else
        return NULL;
    return FindItemByDBIDInRange(pStorage, nID64, nFirst, pStorage->m_nSize);
}

// CGStorageOP::vf19 (0x4B9D40)
int CGStorageOP::CountCanBeMerged(CGStorage* pStorage, int nSlot, CGItem* pItem)
{
    if (nSlot < 0 || nSlot >= pStorage->m_nSize)
        return 0;
    CGItem* pDest = pStorage->GetSlots().at(nSlot);
    if (!pDest || pDest->GetRecord()->ID64 == 0)
        return 0;
    int nMerge = 0;
    return pDest->GetMergeCount(pItem, &nMerge) ? nMerge : 0;
}

// CGStorageOP::vf20 (0x4BA270)
int CGStorageOP::CountItemsHasSameRefObj(CGStorage* pStorage, BOOL bInDB, int nFirst, int nEnd, 
                                         RefObjCommon* pRefObj)
{
    if (!pRefObj)
        return 0;
    if (nFirst < 0 || nEnd > pStorage->m_nSize || nFirst > nEnd)
        return 0;
    int nTotal = 0;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nEnd; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (!pItem)
            continue;
        if (bInDB && pItem->GetRecord()->ID64 == 0)
            continue;
        if (pItem->GetRecord()->m_pRefObj == pRefObj)
            nTotal += pItem->GetStockCount();
    }
    return nTotal;
}

// CGStorageOP::vf21 (0x4BA310)
void CGStorageOP::CountItemsOfSet(CGStorage* pStorage, int nSetID, BYTE* pbyCount)
{
    if (!nSetID)
    {
        BSAssertFail();
        *pbyCount = 0;
        return;
    }
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = 0; i < 13; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (pItem && nSetID == ((RefObjItem*)pItem->GetRecord()->m_pRefObj)->SetID)
            ++*pbyCount;
    }
}

// CGStorageOP::vf22 (0x4BA500)
int CGStorageOP::CountItem(CGStorage* pStorage, int nFirst, int nEnd, int nOccupied)
{
    if (nEnd == -1)
        nEnd = pStorage->m_nSize;
    if (nFirst < 0 || nEnd > pStorage->m_nSize)
        return 0;
    int nTotal = 0;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nEnd; ++i)
    {
        if (vecSlots.at(i) ? nOccupied == 1 : nOccupied == 0)
            ++nTotal;
    }
    return nTotal;
}

// CGStorageOP::vf23 (0x4BA570)
int CGStorageOP::CountEmptySlot(CGStorage* pStorage, int nFirst, int nEnd)
{
    return CountItem(pStorage, nFirst, nEnd, 0);
}

// CGStorageOP::vf24 (0x4BA090)
CGItem* CGStorageOP::GetFirstItem(CGStorage* pStorage, int nFirst, int nEnd, BYTE* pbySlot)
{
    *pbySlot = 0xFF;
    if (nFirst < 0 || nEnd > pStorage->m_nSize || nFirst >= nEnd)
        return NULL;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nEnd; ++i)
    {
        if (vecSlots.at(i))
        {
            *pbySlot = (BYTE)i;
            return vecSlots.at(i);
        }
    }
    return NULL;
}

// CGStorageOP::vf25 (0x4BA100)
BYTE CGStorageOP::RandomSelectNonEmptySlotForDeathPenalty(CGStorage* pStorage, DWORD dwArg)
{
    LogIllegal("CGStorageOP::RandomSelectNonEmptySlotForDeathPenalty", 330);
    return 0xFF;
}

// CGStorageOP::vf26 (0x4BA590)
BOOL CGStorageOP::ItemExists(CGStorage* pStorage, int nFirst)
{
    if (nFirst < 0)
        nFirst = 0;
    int nCount = pStorage->m_nSize;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nCount; ++i)
    {
        if (vecSlots.at(i))
            return 1;
    }
    return 0;
}

// CGStorageOP::vf28 (0x4BA6A0)
void CGStorageOP::MakeAllItemOfflined(CGStorage* pStorage)
{
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (std::vector<CGItem*>::iterator it = vecSlots.begin(); it != vecSlots.end(); ++it)
    {
        if (!*it)
            continue;
        CInstanceItem* pRecord = (*it)->GetRecord();
        // The ID64 setter (update group below 2: no dirty bit).
        DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->ID64, (__int64)0, 0);
    }
}

// CGStorageOP::vf29 (0x4BA720)
void CGStorageOP::WriteToStream(CGStorage* pStorage, CByteStream* pStream, int nMode)
{
    int nSlots = pStorage->m_nSize;
    BYTE byItems = 0;
    int nWritten = 0;
    if (nMode == 1)
    {
        nWritten = nSlots;
        byItems = (BYTE)CountItem(pStorage, 0, -1, 1);
    }
    else
    {
        int nType = pStorage->GetType();
        if (nType == 0)
        {
            nWritten = 9;
            byItems = (BYTE)CountItem(pStorage, 0, 9, 1);
        }
        else if (nType == 5)
        {
            nWritten = 5;
            byItems = (BYTE)CountItem(pStorage, 0, 5, 1);
        }
        else
        {
            BSAssertFail();
            BSAssertFail();
            WORD wTID;
            WORD wOwnerTID = *pStorage->GetOwner()->GetTID(&wTID);
            LogPrintf(0x2000001,
                      "Invalid Storage Type Operation!!! StorageType[%d] OwnerType[%d/%d/%d/%d]",
                      nType, (wOwnerTID >> 2) & 7, (wOwnerTID >> 5) & 3, (wOwnerTID >> 7) & 0xF,
                      wOwnerTID >> 11);
        }
    }
    if (nSlots < byItems)
        BSAssertFail();
    pStream->Write<BYTE>((BYTE)nSlots);
    if (!nSlots)
        return;
    pStream->Write<BYTE>(byItems);
    if (!byItems)
        return;
    for (int i = 0; i < nWritten; ++i)
    {
        CGItem* pItem = GetItem(pStorage, i);
        if (!pItem)
            continue;
        if (nMode == 1)
            pStream->Write<BYTE>((BYTE)i);
        GObj_Cast(pItem)->WriteToStream(pStream, nMode);
    }
}

// CGStorageOP::vf30 (0x4BA880)
void CGStorageOP::WriteRangeToStream(CGStorage* pStorage, int nFirst, int nEnd,
                                     CByteStream* pStream, int nMode)
{
    BYTE byItems = (BYTE)CountItem(pStorage, nFirst, nEnd, 1);
    pStream->Write<BYTE>(byItems);
    if (!byItems)
        return;
    for (int i = nFirst; i < nEnd; ++i)
    {
        CGItem* pItem = GetItem(pStorage, i);
        if (!pItem)
            continue;
        if (nMode == 1)
            pStream->Write<BYTE>((BYTE)i);
        GObj_Cast(pItem)->WriteToStream(pStream, nMode);
    }
}

// CGStorageOP::vf31 (0x4BA910)
void CGStorageOP::RefreshEquipParamEntryForPC(CGStorage* pStorage, DWORD dwArg)
{
    LogIllegal("CGStorageOP::RefreshEquipParamEntryForPC", 781);
}

// CGStorageOP::vf32 (0x4BA940)
void CGStorageOP::RefreshEngagedCOSItem(CGStorage* pStorage, std::vector<CharData>* pvecData)
{
    int nType = pStorage->GetType();
    if ((nType != 0 && nType != 3 && nType != 4) || !pStorage->GetOwner())
    {
        BSAssertFail();
        return;
    }
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    unsigned int nSize = (unsigned int)vecSlots.size();
    for (unsigned int i = (nType != 0) ? 0 : 13; i < nSize; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (pItem && GObj_Cast(pItem)->IsContainerItem() == 1)
            pItem->RefreshEngagedCOS(pvecData);
    }
    unsigned int nData = (unsigned int)pvecData->size();
    for (unsigned int i = 0; i < nData; ++i)
    {
        CharData& data = pvecData->at(i);
        if (data.IsEmpty())
            continue;
        BSAssertFail();
        if (data.m_pRecord)
            LogPrintf(0x2000000, "Not Engaged COS Data is exists!! ID[%d]",
                      (DWORD)((CInstanceCOS*)data.m_pRecord)->ID);
        else
            LogPrintf(0x2000000, "Not Engaged COS Data is exists!! ID[Unknown]");
        data.Release();
    }
    pvecData->clear();
}

// CGStorageOP::vf33 (0x4BAAB0)
BOOL CGStorageOP::CheckEquipsetIntegrity(CGStorage* pStorage)
{
    LogIllegal("CGStorageOP::CheckEquipsetIntegrity", 839);
    return 0;
}

// CGStorageOP::vf34 (0x4BAAE0)
BOOL CGStorageOP::CheckAvatarsetIntegrity(CGStorage* pStorage)
{
    LogIllegal("CGStorageOP::CheckAvatarsetIntegrity", 847);
    return 0;
}

// CGStorageOP::vf35 (0x4BAB10)
void CGStorageOP::ProtectItemsFromPenaltyDrop(CGStorage* pStorage, int nProtect)
{
    if (!pStorage->GetOwner() || pStorage->GetType() == -1)
        return;
    int nCount = pStorage->m_nSize;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = 0; i < nCount; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (pItem)
            pItem->SetItemLock(nProtect);
    }
}

// CGStorageOP::vf36 (0x4BAB70): the record comes from the _Items table (shard table 4). The
// stack count of an expendable, else the OptLevel, the durability and the magic parameters are
// checked against the reference object; the dirty bits of the setters are cleared before the
// item object is made from the record (which keeps it). dw28 / dw2C are not read.
BOOL CGStorageOP::InsertItemWithCreatedItemInDataBase(CGStorage* pStorage, DWORD dwArg, 
                                                      __int64 nID64, __int64 nSerial, 
                                                      int nRefItemID, BYTE bySlot, int nData, 
                                                      BYTE byOptLevel, DWORD dw28, DWORD dw2C, 
                                                      BYTE byMagParamNum, 
                                                      const __int64* pMagParams)
{
    if (GetItem(pStorage, bySlot))
        return 0;
    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(4);
    CInstanceItem* pRecord = static_cast<CInstanceItem*>(pTable->CreateRecord());
    if (!pRecord)
    {
        BSAssertFail();
        return 0;
    }
    pRecord->InitData();
    // The RefItemID setter (update group below 2: no dirty bit).
    DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->RefItemID, nRefItemID, 0);
    pRecord->ResolveRefObj();
    const RefObjItem* pRefObj = static_cast<const RefObjItem*>(pRecord->m_pRefObj);
    if (!pRefObj)
        BSAssertFail();
    if (RefTypeID_Is(pRefObj->TypeID, 0, 3, 3))
    {
        if (!pRefObj->IsWithinMaxStack((WORD)nData))
        {
            if (pTable)
                pTable->FreeRecord(pRecord);
            return 0;
        }
        // sub_42FC10
        DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->Data, nData, 2);
    }
    else
    {
        // sub_7283A0 is RefObjItem::IsValidDurability.
        if (!RefObj_IsValidSlotForItem(pRefObj, byOptLevel) ||
            !pRefObj->IsValidDurability((DWORD)nData))
        {
            if (pTable)
                pTable->FreeRecord(pRecord);
            return 0;
        }
        if (byMagParamNum > pRefObj->MaxMagicOptCount)
            BSAssertFail();
        if (byMagParamNum >= pRefObj->MaxMagicOptCount)
            byMagParamNum = pRefObj->MaxMagicOptCount;
        for (int i = 0; i < (int)byMagParamNum; ++i)
        {
            if (!pMagParams)
                BSAssertFail();
            DWORD dwValue = (DWORD)(pMagParams[i] >> 32);
            WORD wMagicOptID = (WORD)pMagParams[i];
            // sub_7281F0 is RefData_IsMagicOptEntryAllowed.
            if (!RefData_IsMagicOptEntryAllowed(pRefObj, wMagicOptID))
            {
                if (pTable)
                    pTable->FreeRecord(pRecord);
                return 0;
            }
            // The magic option tables of the reference data (+0x268).
            RefMagicOptTables* pMagicOpt =
                &GetSingleton_CGameReferenceData()->m_MagicOpt;
            RefMagicOptLevel* pLevel = pMagicOpt->FindMagicOptLevelEntry(wMagicOptID);
            if (!pLevel)
                BSAssertFail();
            if (!MagOptEachLevel_IsValueInRange(pLevel->pGroup, dwValue, pLevel->MLevel))
            {
                if (pTable)
                    pTable->FreeRecord(pRecord);
                return 0;
            }
            pRecord->SetMagParam(i, pMagParams[i]);
        }
        DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->OptLevel, byOptLevel, 3);
        DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->Data, nData, 2);
        DBRecord_SetColumn(pRecord, CInstanceItem::s_TableInfo, pRecord->MagParamNum,
                           byMagParamNum, 5);
    }
    pRecord->m_qwDirty = 0;
    CGItem* pItem = GetSingleton_CGObjFactory()->CreateItem(pRecord, dwArg, 0, 0, 1);
    if (!pItem)
    {
        if (pTable)
            pTable->FreeRecord(pRecord);
        return 0;
    }
    SetItem(pStorage, bySlot, pItem);
    GObj_Cast(pItem)->SetID64(nID64);
    pItem->SetSerial(nSerial);
    return 1;
}

// CGStorageOP::vf37 (0x4BAEA0)
void CGStorageOP::CheckRentalItemValidity(CGStorage* pStorage)
{
    LogIllegal("CGStorageOP::CheckRentalItemValidity", 980);
}

// CGStorageOP::vf38 (0x4BAED0)
BOOL CGStorageOP::PushItem(CGStorage* pStorage, DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    LogIllegal("CGStorageOP::PushItem", 988);
    return 0;
}

// CGStorageOP::vf39 (0x4BAF00)
BOOL CGStorageOP::AttachLinkedStorageToItem(CGStorage* pStorage, DWORD_PTR dwArg)
{
    LogIllegal("CGStorageOP::AttachLinkedStorageToItem", 1006);
    return 0;
}

// CGStorageOP::vf40 (0x4BAF30)
BOOL CGStorageOP::CanPushItem(CGStorage* pStorage, DWORD_PTR dwArg)
{
    LogIllegal("CGStorageOP::CanPushItem", 1014);
    return 0;
}

// CGStorageOP::vf41 (0x4BAF60)
BYTE CGStorageOP::GetLatestAvailableSlot(CGStorage* pStorage)
{
    LogIllegal("CGStorageOP::GetLatestAvailableSlot", 1022);
    return 0;
}

// CGStorageOP::vf42 (0x4BAF90)
void CGStorageOP::ApplySetItemOptLevel2ThisGroup(CGStorage* pStorage, DWORD_PTR dwArg1, 
                                                 DWORD dwArg2)
{
    LogIllegal("CGStorageOP::ApplySetItemOptLevel2ThisGroup", 1030);
}

// CGStorageOP::vf43 (0x4BAFC0)
void CGStorageOP::UpdateRentItemInEquipSlot(CGStorage* pStorage)
{
    LogIllegal("CGStorageOP::UpdateRentItemInEquipSlot", 1039);
}

// CGStorageOP::vf44 (0x4B9A80)
void CGStorageOP::Release()
{
    if (m_bInUse)
    {
        m_bInUse = false;
        s_Pool.Free(this);
    }
    else
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
                  "CGStorageOP");
        BSAssertFail();
    }
}
