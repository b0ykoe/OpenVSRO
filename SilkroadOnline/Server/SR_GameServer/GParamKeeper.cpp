#include "SR_GameServer/GParamKeeper.h"

#include "BSLib/BSDebug.h"
#include "BSNet/NetEngineLog.h"
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/PoolObject.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GObjExtern.h"

#include <string>
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefDataShop.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/InstanceItem.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GItemExpendable.h"

// "CLAMP() ==> ..." names the original source file (line 301).
static const char s_szParamKeeperFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GParamKeeper.cpp";

// sub_485E50 (object in esi; GObj.cpp, declared in OpenMarket.h): CGame::RemoveObject.

WORD CGStorage::MoveItemInside(STORAGE_UPDATE* pUpdate)
{
    if (pUpdate->m_bySrcSlot == pUpdate->m_bySlot)
        return 0x1806;
    int nFrom = pUpdate->m_bySrcSlot;
    if (nFrom < 0 || nFrom >= m_nSize)
        return 0x1806;
    int nTo = pUpdate->m_bySlot;
    if (nTo < 0 || nTo >= m_nSize)
        return 0x1806;
    if (!GetItem(nFrom))
        return 0x1809;
    if ((short)pUpdate->m_wCount <= 0)
        return 0x1829;

    CGItem* pFrom = GetItem(pUpdate->m_bySrcSlot);
    if (!pFrom || !pFrom->HasID64())
        return 3;
    CGItem* pTo = GetItem(pUpdate->m_bySlot);
    if (!pTo)
    {
        if (GObj_Cast(pFrom)->IsExpendables() != 1)
        {
            pUpdate->m_byMoveType = 0;
            MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
            return 1;
        }
        if ((short)pUpdate->m_wCount == pFrom->GetStockCount())
        {
            pUpdate->m_byMoveType = 0;
            MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
            return 1;
        }
        int nCount = (short)pUpdate->m_wCount;
        if (nCount >= pFrom->GetStockCount())
            return 0x1814;
        if (m_nType != 0)
            return 5;
        pUpdate->m_byMoveType = 2;
        if (!SplitItemTo(pUpdate->m_bySrcSlot, pUpdate->m_bySlot, nCount))
            return 2;
        return 1;
    }

    if (!pTo->HasID64())
        return 3;
    int nMerge = CountCanBeMerged(pUpdate->m_bySlot, pFrom);
    if (nMerge <= 0)
    {
        pUpdate->m_byMoveType = 3;
        SwapItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
        return 1;
    }
    if (!GObj_Cast(pFrom)->IsExpendables() || !GObj_Cast(pTo)->IsExpendables())
    {
        BSAssertFail();
        return 2;
    }
    pUpdate->m_byMoveType = 1;
    pUpdate->m_wCount = (WORD)nMerge;
    pFrom->AddStockCount(-nMerge);
    pTo->AddStockCount(nMerge);
    if (!pFrom->GetStockCount())
    {
        RemoveItemByUpdate(pUpdate, 0);
        pUpdate->m_adwParam[0] = 0;
        return 1;
    }
    pUpdate->m_adwParam[0] = (GObj_Cast(pFrom)->IsGoldType1() == 0);
    if (((CGItemExpendable*)pTo)->IsFullStack())
        GetSingleton_CLogBuilder()->LogStorageUpdate(pUpdate);
    return 1;
}

BYTE CGObjPC::FindStackSlotByCodeName(const char* pszCodeName, int nCount)
{
    CGStorage* pInventory = GetInventory();
    int nLast = pInventory->m_nSize;
    int nFirst = pInventory->GetFirstItemSlot();
    BYTE bySlot = 0xFF;
    std::string strCodeName(pszCodeName, strlen(pszCodeName));
    const BYTE* pRefObj = GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName);
    if (!pRefObj)
        return 0xFF;
    WORD wTypeID = ((const RefObjCommon*)pRefObj)->TypeID;
    if ((wTypeID & 2) || (wTypeID & 0x1C) != 0xC)
        return 0xFF;

    for (int n = nFirst; n < nLast; ++n)
    {
        bySlot = 0xFF;
        CGItem* pItem = pInventory->FindItemHasSameRefObj(nFirst, nLast,
                                                       (RefObjCommon*)pRefObj, &bySlot);
        if (!pItem)
            continue;
        CInstanceItem* pRecord = pItem->GetRecord();
        if (!pRecord->m_pRefObj)
            BSAssertFail();
        int nMaxStack = ((const RefObjItem*)pRecord->m_pRefObj)->MaxStack;
        if (pItem->GetStockCount() + nCount <= nMaxStack)
            return bySlot;
        nFirst = bySlot + 1;
    }
    return 0xFF;
}

BYTE CGObjPC::FindSlotForItem(CGItem* pItem)
{
    CGStorage* pInventory = GetInventory();
    if (!GObj_Cast(pItem)->IsExpendables())
        return pInventory->FindFirstEmptySlot(pInventory->GetFirstItemSlot());

    int nFirst = pInventory->GetFirstItemSlot();
    int nLast = pInventory->m_nSize;
    int nStart = nFirst;
    BYTE bySlot = 0xFF;
    if (nLast <= 0)
        return 0xFF;
    for (int n = 0; ; )
    {
        CGItem* pSame = pInventory->FindSameItem(pItem, nStart, &bySlot);
        if (!pSame)
            return pInventory->FindFirstEmptySlot(nFirst);
        if (pSame->GetRecord()->ID64)
        {
            int nMerge = 0;
            if (pSame->GetMergeCount(pItem, &nMerge) == 1 &&
                pItem->GetStockCount() <= nMerge)
            {
                return bySlot;
            }
        }
        if (nStart >= nLast)
            return pInventory->FindFirstEmptySlot(nFirst);
        nStart = bySlot + 1;
        if (++n >= nLast)
            return 0xFF;
    }
}

WORD CGObjPC::PickItemIntoInventory(CGItem* pItem, STORAGE_UPDATE* pUpdate)
{
    BYTE bySlot;
    if (GObj_Cast(pItem)->IsGold() == 1)
    {
        __int64 nGold = (DWORD)pItem->GetRecord()->Data;
        bySlot = 0xFE;
        if (nGold >= 0x7FFFFFFFFFFFFFFF)
            BSAssertFail();
        if (RefPrice::GetCurrencyTypeTable()[0] == 3 &&
            ((*pUpdate).GetPrice()).GetSilkCost())
        {
            BSAssertFail();
        }
        else
        {
            pUpdate->m_List.nCount |= 1;
            pUpdate->m_List.anValue[0] = nGold;
        }
    }
    else
    {
        bySlot = FindSlotForItem(pItem);
        if (bySlot == 0xFF)
            return 0x1807;
    }

    pUpdate->m_bySlot = bySlot;
    if (pItem->PickUp(bySlot, (CGObjChar*)this) == 1)
    {
        // CGItem +0x14C, the owner (slot 321)
        if ((DWORD_PTR)pItem->m_pOwner)
            BSAssertFail();
        pUpdate->m_adwParam[0] = 1;
        GetSingleton_CGame()->RemoveObject(GObj_Cast(pItem));
        return 1;
    }
    CGStorage* pInventory = GetInventory();
    if (pInventory->GetItem(bySlot))
        BSAssertFail();
    pUpdate->m_adwParam[0] = 0;
    pInventory->SetItem(pUpdate->m_bySlot, pItem);
    return 1;
}

WORD CGObjPC::DropInventoryItem(STORAGE_UPDATE* pUpdate)
{
    CGStorage* pInventory = GetInventory();
    int nSlot = pUpdate->m_bySrcSlot;
    if (nSlot < 0 || nSlot >= pInventory->m_nSize)
        return 0x1806;
    CGItem* pItem = pInventory->GetItem(nSlot);
    if (!pItem)
        return 0x1809;
    if (!pItem->GetRecord()->ID64)
        return 3;
    CGObj* pObj = GObj_Cast(pItem);
    if (pObj->IsContainerItem())
    {
        WORD wTypeID;
        if (!InstanceItem_IsTypeID(*GObj_Cast(pObj)->GetTID(&wTypeID), 2, 2))
            return 0x1838;
    }
    if (!pObj->CanDrop())
        return 0x1838;

    pUpdate->m_adwParam[1] = (DWORD_PTR)pItem;
    pUpdate->m_adwParam[2] = pObj->m_dwGameID;
    pUpdate->m_adwParam[3] = pObj->GetRefObjID();
    pInventory->PopItem(pUpdate->m_bySrcSlot);
    pItem->SetPickOwner((DWORD)-1);
    GOBJ_POSITION pos;
    DWORD dwWorld = *(DWORD*)GObj_Cast(this)->GetWorldID(&pos);
    GOBJ_PLACE place = (GObj_Cast(this))->GetPlace();
    if (pItem->DropToGround(dwWorld, place.dw00, place.dw04, place.wRegionID, place.x, place.y,
                     place.z, 6) != 1)
    {
        GetSingleton_CGame()->RemoveObject(pObj);
        pUpdate->m_adwParam[1] = 0;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CParamElementCategory

CParamElementCategory* CParamElementCategory::Create()
{
    CParamElementCategory* pCategory = s_Pool.Alloc();
    pCategory->m_bInUse = true;
    return pCategory;
}

void CParamElementCategory::Destroy(CParamElementCategory** ppCategory)
{
    if (*ppCategory)
    {
        if ((*ppCategory)->m_bInUse)
        {
            (*ppCategory)->m_bInUse = false;
            s_Pool.Free(*ppCategory);
        }
        *ppCategory = NULL;
    }
}

void CParamElementCategory::Release()
{
    if (m_bInUse)
    {
        m_bInUse = false;
        s_Pool.Free(this);
    }
    else
    {
        PoolObject_LogDoubleRelease("CParamElementCategory");
    }
}

void CParamElementCategory::Init(int nKind)
{
    m_nKind = nKind;
    if (m_mapElement.size())
        BSAssertFail();
    m_bDirty = 0;
    m_fValue = 0.0f;
}

void CParamElementCategory::Set(DWORD_PTR dwKey, float fValue)
{
    ParamElementMap::iterator it = m_mapElement.find(dwKey);
    if (it == m_mapElement.end())
    {
        PARAM_ELEMENT element;
        element.dwKey = dwKey;
        element.fValue = fValue;
        m_mapElement.insert(ParamElementMap::value_type(dwKey, element));
        m_bDirty = 1;
    }
    else
    {
        it->second.fValue = fValue;
        m_bDirty = 1;
    }
}

BYTE CParamElementCategory::Remove(DWORD_PTR dwKey)
{
    ParamElementMap::iterator it = m_mapElement.find(dwKey);
    if (it == m_mapElement.end())
        return 0;
    m_mapElement.erase(it);
    m_bDirty = 1;
    return (BYTE)(m_nKind + 1);
}

float CParamElementCategory::Calc()
{
    if (m_bDirty)
    {
        m_fValue = 0.0f;
        if (m_nKind == PARAM_CATEGORY_PERCENT)
            m_fValue = 100.0f;
        for (ParamElementMap::iterator it = m_mapElement.begin(); it != m_mapElement.end(); ++it)
        {
            if (m_nKind == PARAM_CATEGORY_PERCENT)
            {
                m_fValue = (float)(it->second.fValue * m_fValue / 100.0);
            }
            else if (m_nKind == PARAM_CATEGORY_MULTIPLY)
            {
                double dValue = it->second.fValue / 100.0 + 1.0;
                if (0.0f != m_fValue)
                    dValue = dValue * m_fValue;
                m_fValue = (float)dValue;
            }
            else
            {
                m_fValue = it->second.fValue + m_fValue;
            }
        }
        m_bDirty = 0;
    }
    return m_fValue;
}

float CParamElementCategory::Get(DWORD_PTR dwKey)
{
    ParamElementMap::iterator it = m_mapElement.find(dwKey);
    if (it == m_mapElement.end())
        return 0.0f;
    return it->second.fValue;
}

// ---------------------------------------------------------------------------------------------
// CParam

CParam* CParam::Create()
{
    CParam* pParam = s_Pool.Alloc();
    pParam->m_bInUse = true;
    return pParam;
}

void CParam::Destroy(CParam** ppParam)
{
    if (*ppParam)
    {
        if ((*ppParam)->m_bInUse)
        {
            (*ppParam)->m_bInUse = false;
            s_Pool.Free(*ppParam);
        }
        *ppParam = NULL;
    }
}

void CParam::Release()
{
    if (m_bInUse)
    {
        m_bInUse = false;
        s_Pool.Free(this);
    }
    else
    {
        PoolObject_LogDoubleRelease("CParam");
    }
}

void CParam::Init(WORD wID, float fMin, float fMax, float fBase, float fNeutral)
{
    m_fMin = fMin;
    m_bDirty = 0;
    m_wID = wID;
    m_fMax = fMax;
    m_fValue = fBase;
    m_fBase = fBase;
    m_fNeutral = fNeutral;
    for (int i = 0; i < PARAM_CATEGORY_COUNT; ++i)
        m_apCategory[i] = NULL;
}

void CParam::Reset()
{
    for (int i = 0; i < PARAM_CATEGORY_COUNT; ++i)
    {
        if (m_apCategory[i])
        {
            // STL_tree_EraseSubtree_443690_wrap (0x4B2D30)
            m_apCategory[i]->m_mapElement.clear();
            CParamElementCategory::Destroy(&m_apCategory[i]);
            m_apCategory[i] = NULL;
        }
    }
    m_wID = 0;
    m_mapLink.clear();
}

void CParam::SetModifier(int nKind, DWORD_PTR dwKey, float fValue)
{
    if (m_fNeutral == fValue)
        return;
    if (!m_apCategory[nKind])
    {
        CParamElementCategory* pCategory = CParamElementCategory::Create();
        m_apCategory[nKind] = pCategory;
        pCategory->Init(nKind);
    }
    m_apCategory[nKind]->Set(dwKey, fValue);
    m_bDirty = 1;
    UpdateLinks();
}

void CParam::AddLink(CParam* pTarget, int nKind)
{
    ParamLinkMap::iterator it = m_mapLink.find(pTarget);
    if (it == m_mapLink.end())
    {
        PARAM_LINK link;
        link.nKind = nKind;
        link.dw04 = 0;
        link.pTarget = pTarget;
        m_mapLink.insert(ParamLinkMap::value_type(pTarget, link));
    }
}

void CParam::UpdateLinks()
{
    for (ParamLinkMap::iterator it = m_mapLink.begin(); it != m_mapLink.end(); ++it)
    {
        float fValue = GetValue();
        it->second.pTarget->SetModifier(it->second.nKind, (DWORD_PTR)this, fValue);
    }
}

BYTE CParam::Remove(DWORD_PTR dwKey)
{
    BYTE bRemoved = 0;
    for (int i = 0; i < PARAM_CATEGORY_COUNT; ++i)
    {
        if (m_apCategory[i])
            bRemoved |= m_apCategory[i]->Remove(dwKey);
    }
    if (bRemoved)
    {
        m_bDirty = 1;
        if (m_mapLink.size() != 0)
        {
            Calc();
            UpdateLinks();
        }
    }
    return bRemoved;
}

void CParam::Calc()
{
    if (!m_bDirty)
        return;

    float afValue[PARAM_CATEGORY_COUNT];
    afValue[PARAM_CATEGORY_BASE] = 0.0f;
    afValue[PARAM_CATEGORY_RATE] = 0.0f;
    afValue[PARAM_CATEGORY_MULTIPLY] = 0.0f;
    afValue[PARAM_CATEGORY_PERCENT] = 100.0f;
    BOOL bAny = FALSE;
    for (int i = 0; i < PARAM_CATEGORY_COUNT; ++i)
    {
        if (m_apCategory[i])
        {
            afValue[i] = m_apCategory[i]->Calc();
            bAny = TRUE;
        }
    }
    if (!bAny)
    {
        m_bDirty = 0;
        m_fValue = m_fBase;
        return;
    }

    if (!m_apCategory[PARAM_CATEGORY_BASE])
        afValue[PARAM_CATEGORY_BASE] = m_fBase;
    float fValue = (float)((afValue[PARAM_CATEGORY_RATE] + 100.0) *
                           afValue[PARAM_CATEGORY_BASE] / 100.0);
    m_fValue = fValue;
    if (afValue[PARAM_CATEGORY_MULTIPLY] != 0.0f)
    {
        if (0.0f == fValue)
            m_fValue = afValue[PARAM_CATEGORY_MULTIPLY];
        else
            m_fValue = afValue[PARAM_CATEGORY_MULTIPLY] * fValue;
    }
    m_fValue = (float)(afValue[PARAM_CATEGORY_PERCENT] / 100.0 * m_fValue);

    if (m_fMax < m_fMin)
    {
        NetEngineLog(0x2000001,
                     "CLAMP() ==> min(%.3f) exceeded max(%.3f) value), File: %s, Line: %d",
                     (double)m_fMin, (double)m_fMax, s_szParamKeeperFile, 301);
        m_fValue = m_fMin;
    }
    if (m_fMin > m_fValue)
    {
        m_bDirty = 0;
        m_fValue = m_fMin;
    }
    else if (m_fMax > m_fValue)
    {
        m_bDirty = 0;
    }
    else
    {
        m_bDirty = 0;
        m_fValue = m_fMax;
    }
}

float CParam::GetBaseModifier(DWORD_PTR dwKey)
{
    if (!m_apCategory[PARAM_CATEGORY_BASE])
        return 0.0f;
    return m_apCategory[PARAM_CATEGORY_BASE]->Get(dwKey);
}
