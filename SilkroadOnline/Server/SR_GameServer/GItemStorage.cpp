#include "SR_GameServer/GItemStorage.h"

#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ByteStream.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/GObjFactory.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemCOSSummoner.h"
#include "SR_GameServer/GItemMonsterCapsule.h"

CChunkAllocatorST<CGItemStorage> g_GItemStoragePool(NULL, 0, 500, "CGItemStorage");

namespace
{

// The RefObjItem of an item's record, NULL when it is not resolved.
inline const RefObjItem* GItemStorage_GetRefItem(CGItem* pItem)
{
    return (const RefObjItem*)GObj_Cast(pItem)->m_pRecord->m_pRefObj;
}

}

// The CGStorage member is constructed (sub_4B74E0) and destroyed by the compiler.
CGItemStorage::CGItemStorage()
{
}

CGItemStorage::~CGItemStorage()
{
}

void CGItemStorage::Reset()
{
    CGItemContainer::Reset();
}

// sub_4A2EF0 is slot 0 of CGItemCOSSummoner and CGItemMonsterCapsule too.
void CGItemCOSSummoner::Reset()
{
    CGItemContainer::Reset();
}

void CGItemMonsterCapsule::Reset()
{
    CGItemContainer::Reset();
}

BOOL CGItemStorage::Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                               DWORD_PTR dwArg4, DWORD_PTR dwArg5)
{
    return CGItem::Initialize(dwWorldLayer, dwGameID, pRecord, dwArg4, dwArg5) == 1;
}

void CGItemStorage::FreeToPool(CGObj** ppObj)
{
    CGObj* pObj = *ppObj;
    if (!pObj)
        return;
    if (pObj->m_byInUse)
    {
        pObj->m_byInUse = 0;
        pObj->Release();
        g_GItemStoragePool.Free((CGItemStorage*)pObj);
    }
    else
    {
        LogPrintf(0x2000000, "why do you about to delete already deleted !!! [%s]",
                  "CGItemStorage");
        BSAssertFail();
    }
    *ppObj = NULL;
}

void CGItemStorage::Release()
{
    m_Storage.Clear();
    CGItemContainer::Release();
}

void CGItemStorage::WriteToStream(CByteStream* pStream, int nMode)
{
    CGItem::WriteToStream(pStream, nMode);
    if (nMode == 1)
        pStream->Write<DWORD>((DWORD)CountStoredItems());
}

BOOL CGItemStorage::LoadEmptyStorage(__int64 nID64)
{
    if (GetID64() != nID64)
        return FALSE;

    PCDATA_ITEM_ENTRY entry;
    entry.vecValue.erase(entry.vecValue.begin(), entry.vecValue.end());
    entry.listItem.clear();
    if (!entry.Apply((CGItem*)this))
        return FALSE;

    ((CInstanceItem*)m_pRecord)->SetColumn(&InstanceItemData::Data, 0xFF);
    return TRUE;
}

int CGItemStorage::CountStoredItems()
{
    if (!m_Storage.m_pOwner || m_Storage.m_nType == -1)
        return -1;
    return GetStorage()->CountItemsHasSameRefObj(1, 0, 0, NULL);
}

// sub_4A2D70
CGObj* GObjPool_New3_2_3()
{
    CGItemStorage* pObj = g_GItemStoragePool.Alloc();
    pObj->Reset();
    pObj->m_byInUse = 1;
    return pObj;
}

// sub_4A31C0
CGStorage* CGItem::GetLinkedStorage()
{
    CGStorage* pStorage = &((CGItemStorage*)this)->m_Storage;
    if (!pStorage->m_pOwner || pStorage->m_nType == -1)
        return NULL;
    return pStorage;
}

// sub_4A30E0
BOOL PCDATA_ITEM_ENTRY::Apply(CGItem* pItem)
{
    const RefObjItem* pRef = GItemStorage_GetRefItem(pItem);
    int nRowLimit = pRef ? pRef->Params[8].Param : 0;
    int nValues = (int)vecValue.size();
    if (nRowLimit < nValues)
    {
        BSAssertFail();
        return FALSE;
    }
    return (((CGItemStorage*)pItem)->GetStorage())->LoadItems(nRowLimit, 6, 
                              (DWORD_PTR)pItem->m_pOwner, &listItem, 0, 0, this) != 0;
}

// sub_4A3150
BOOL CGItem::IsMatchingExpendable(CGItem* pOther)
{
    WORD wTypeID;
    WORD wTID = *GObj_Cast(GObj_Cast(pOther))->GetTID(&wTypeID);
    if ((wTID & 2) || (wTID & 0x1C) != 0xC || (wTID & 0x60) != 0x60)
        return FALSE;
    const RefObjItem* pOtherRef = GItemStorage_GetRefItem(pOther);
    int nOther = pOtherRef ? pOtherRef->Params[9].Param : 0;
    const RefObjItem* pRef = GItemStorage_GetRefItem(this);
    int nThis = pRef ? pRef->Params[9].Param : 0;
    if (nOther != nThis)
        return FALSE;
    return GetRentType() == 0;
}
