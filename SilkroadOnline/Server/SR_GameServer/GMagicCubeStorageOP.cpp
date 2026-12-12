#include "SR_GameServer/GMagicCubeStorageOP.h"

#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/InstanceItem.h"

C_ASSERT(FIELD_OFFSET(CGMagicCubeStorageOP, m_bInUse) == 0x08);

// The pool initializers are not in this part (name string user sub_4BE5B0);
// CGMagicCubeStorageOP::vf44 (0x4BC090).
GSTORAGEOP_IMPLEMENT_POOL(CGMagicCubeStorageOP)

int CGMagicCubeStorageOP::GetMaxStack(CInstanceItem* pRecord)
{
    if (!pRecord->m_pRefObj)
        BSAssertFail();
    return static_cast<const RefObjItem*>(pRecord->m_pRefObj)->MaxStack;
}

// CGMagicCubeStorageOP::vf02 (0x4BC370): only a full last stack is popped. The sub-operation
// (+3C the item from the update's +40, +40 / +44 the cube count before / after) goes into the
// update first; sub_4BC5E0 is its push_back.
CGItem* CGMagicCubeStorageOP::PopItemByUpdate(CGStorage* pStorage, INT_PTR nSlot)
{
    STORAGE_UPDATE* pUpdate = (STORAGE_UPDATE*)nSlot;
    int nLast = GetLatestAvailableSlot(pStorage);
    if (nLast == 0xFF)
        return NULL;
    CGItem* pItem = GetItem(pStorage, nLast);
    if (!pItem)                                 // an empty cube gives slot 0
        return NULL;
    int nRoom = GetMaxStack(pItem->GetRecord()) - pItem->GetRecord()->Data;
    STORAGE_UPDATE update;
    update.m_byOperation = pUpdate->m_byOperation;
    update.m_pPC = pUpdate->m_pPC;
    update.m_pPC2 = pUpdate->m_pPC2;
    update.m_adwParam[1] = pUpdate->m_adwParam[2];
    update.m_adwParam[2] = CountItemsHasSameRefObj(pStorage, 1, 0, 0, NULL);
    update.m_adwParam[3] = update.m_adwParam[2] - (short)pUpdate->m_wCount;
    if (nRoom)
        return NULL;
    update.m_bySlot = pUpdate->m_bySlot;
    update.m_byMoveType = 0;
    update.m_bySrcSlot = (BYTE)nLast;
    pUpdate->m_vecSub.push_back(update);
    return CGStorageOP::PopItem(pStorage, update.m_bySrcSlot);
}

// CGMagicCubeStorageOP::vf20 (0x4BC570): the stack counts of every item from nFirst on (with
// bInDB only those with a database ID); nEnd and pRefObj are not read.
int CGMagicCubeStorageOP::CountItemsHasSameRefObj(CGStorage* pStorage, BOOL bInDB, int nFirst, 
                                                  int nEnd, RefObjCommon* pRefObj)
{
    int nCount = pStorage->m_nSize;
    if (nFirst > nCount)
        return 0;
    int nSum = 0;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = nFirst; i < nCount; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (pItem && (!bInDB || pItem->GetRecord()->ID64))
            nSum += pItem->GetStockCount();
    }
    return nSum;
}

// CGMagicCubeStorageOP::vf38 (0x4BC150): the item of the update's source slot (+03) goes into
// the slot after the last stack when that stack is full, else onto the last slot, which must
// then be empty; the sub-operation goes into the update. 0 (asserted) when the slot is taken or
// past the end.
BOOL CGMagicCubeStorageOP::PushItem(CGStorage* pStorage, DWORD_PTR dwArg1, DWORD_PTR dwArg2)
{
    STORAGE_UPDATE* pUpdate = (STORAGE_UPDATE*)dwArg1;
    CGStorage* pSource = (CGStorage*)dwArg2;
    CGItem* pItem = pSource->GetItem(pUpdate->m_bySrcSlot);
    if ((DWORD)pItem->GetRecord()->Data >= 0x7FFF)
        BSAssertFail();
    pUpdate->m_wCount = (WORD)pItem->GetRecord()->Data;
    pUpdate->m_adwParam[1] = (DWORD_PTR)pItem;
    BYTE bySlot = GetLatestAvailableSlot(pStorage);
    if (bySlot == 0xFF)
        return 0;
    int nSlot = bySlot;
    CGItem* pLast = GetItem(pStorage, nSlot);
    if (pLast)
    {
        CInstanceItem* pRecord = pLast->GetRecord();
        int nData = pRecord->Data;
        if (nData == GetMaxStack(pRecord))
        {
            ++bySlot;
            nSlot = bySlot;
            pLast = GetItem(pStorage, nSlot);
        }
    }
    STORAGE_UPDATE update;
    update.m_byOperation = pUpdate->m_byOperation;
    update.m_pPC = pUpdate->m_pPC;
    update.m_pPC2 = pUpdate->m_pPC2;
    update.m_bySrcSlot = pUpdate->m_bySrcSlot;
    update.m_bySlot = bySlot;
    update.m_adwParam[1] = (DWORD_PTR)pSource->GetItem(pUpdate->m_bySlot);
    update.m_adwParam[2] = CountItemsHasSameRefObj(pStorage, 1, 0, 0, NULL);
    update.m_adwParam[3] = update.m_adwParam[2] + (short)pUpdate->m_wCount;
    if (!pLast && nSlot < pStorage->m_nSize)
    {
        update.m_byMoveType = 0;
        pSource->PopItem(update.m_bySrcSlot);
        SetItem(pStorage, update.m_bySlot, pItem);
        pUpdate->m_vecSub.push_back(update);
        return 1;
    }
    BSAssertFail();
    return 0;
}

// CGMagicCubeStorageOP::vf40 (0x4BC4F0): the empty slots times MaxStack plus the room on the
// last stack hold the count of the item.
BOOL CGMagicCubeStorageOP::CanPushItem(CGStorage* pStorage, DWORD_PTR dwArg)
{
    CGItem* pItem = (CGItem*)dwArg;
    int nMaxStack = GetMaxStack(pItem->GetRecord());
    DWORD dwRoom = FindTotalEmptySlot(pStorage, 0) * nMaxStack;
    CGItem* pLast = GetItem(pStorage, GetLatestAvailableSlot(pStorage));
    if (pLast && (DWORD)pLast->GetRecord()->Data < (DWORD)nMaxStack)
        dwRoom += pLast->GetRecord()->Data;
    return dwRoom >= (DWORD)pItem->GetRecord()->Data;
}

// CGMagicCubeStorageOP::vf41 (0x4BC0C0): the last slot of the filled run from slot 0 (also 0
// for an empty cube); 0xFF (asserted) when an item follows a gap.
BYTE CGMagicCubeStorageOP::GetLatestAvailableSlot(CGStorage* pStorage)
{
    int nCount = pStorage->m_nSize;
    if (nCount < 0)
        return 0xFF;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    int nSlot = 0;
    while (nSlot < nCount && vecSlots.at(nSlot))
        ++nSlot;
    for (int i = nSlot; i < nCount; ++i)
    {
        if (vecSlots.at(i))
        {
            BSAssertFail();
            return 0xFF;
        }
    }
    if (!nSlot)
        return 0;
    return (BYTE)(nSlot - 1);
}
