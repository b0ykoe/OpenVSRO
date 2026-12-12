#include "SR_GameServer/MakeStuff.h"

#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataMisc.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerFramework/ServerDataExtern.h"
#include "SR_GameServer/Enchant_Reinforce.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/Transaction.h"

#include "SR_GameServer/Enchant_EnchantAvatarItem.h"
#include <stdlib.h>
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/ReferenceData.h"
#include "SR_GameServer/AsyncQuery.h"
#include "SR_GameServer/GItemEquip.h"

namespace
{

const WORD MSG_MAKESTUFF_ACK        = 0xB155;

// The error answer of a failed tick step (sub_50A460).
const WORD MSG_MAKESTUFF_STEP_ERR   = 0x3156;

// The character state of a running make-stuff job (slot 171).
const DWORD CHAR_STATE_MAKESTUFF    = 15;

// The _LogItem operations.
const BYTE LOG_ITEM_COMPOUND        = 0x88;

const BYTE LOG_ITEM_RESOLVE         = 0x8A;

// The AddItem_EXT results that count as added (0x189A: added, the inventory event is late).
const WORD ADD_ITEM_DONE            = 1;

const WORD ADD_ITEM_DONE_2          = 0x189A;

const char RONDO_CODE_NAME[]        = "ITEM_ETC_ARCHEMY_RONDO_01";   // material resolution

typedef std::vector<PC_MAKESTUFF_ENTRY*> MakeStuffItems;

typedef std::vector<PC_MAKESTUFF_ENTRY> MakeStuffStacks;

inline WORD GetTypeID(CGItem* pItem)
{
    WORD wTypeID;
    return *((CGObj*)pItem)->GetTID(&wTypeID);
}

// sub_50CD40 (TypeID in eax): item 3-3-11-4.
BOOL RefTypeID_Is_3_3_11_4(const WORD* pwTypeID)
{
    return InstanceItem_IsTypeID(*pwTypeID, 3, 11, 4);
}

// sub_50CD00 (TypeID in eax): item 3-3-11-5.
BOOL RefTypeID_Is_3_3_11_5(const WORD* pwTypeID)
{
    return InstanceItem_IsTypeID(*pwTypeID, 3, 11, 5);
}

inline BOOL IsRondoType(WORD wTypeID)
{
    return InstanceItem_IsTypeID(wTypeID, 3, 11, 6);
}

// CompareStringA(0x400, NORM_IGNORECASE | NORM_IGNOREKANATYPE) == CSTR_EQUAL, the length of the
// second string taken first.
inline BOOL StrEqualNoCase(const char* psz1, const char* psz2)
{
    int n2 = lstrlenA(psz2);
    int n1 = lstrlenA(psz1);
    return CompareStringA(0x400, 0x10001, psz1, n1, psz2, n2) == CSTR_EQUAL;
}

inline const RefObjItem* GetRefItem(CGItem* pItem)
{
    return static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj);
}

// Params[nIndex].Param of the reference item; 0 for an index from 20 on or no reference.
inline DWORD GetItemParam(CGItem* pItem, int nIndex)
{
    const RefObjItem* pRef = GetRefItem(pItem);
    if (nIndex >= RefObjItem::PARAM_COUNT || !pRef)
        return 0;
    return pRef->Params[nIndex].Param;
}

inline const RefObjItem* FindRefItem(const std::string& strCodeName)
{
    return reinterpret_cast<const RefObjItem*>(
        GetSingleton_CGameReferenceData()->FindObjByCodeName(strCodeName));
}

inline MakeStuffItems& GetItems(CGObjPC* pPC)
{
    return pPC->m_MakeStuff.vecOwned;
}

inline MakeStuffStacks& GetRondoStacks(CGObjPC* pPC)
{
    return pPC->m_MakeStuff.vec22;
}

// sub_50C3B0 (vector in eax, value in edi): push_back of a new'd entry.
inline void AddEntry(CGObjPC* pPC, PC_MAKESTUFF_ENTRY* pEntry)
{
    GetItems(pPC).push_back(pEntry);
}

inline PC_MAKESTUFF_ENTRY* NewEntry()
{
    PC_MAKESTUFF_ENTRY* pEntry = (PC_MAKESTUFF_ENTRY*)operator new(sizeof(PC_MAKESTUFF_ENTRY));
    if (pEntry)
    {
        pEntry->dw4 = 0;
        pEntry->dw8 = 0;
        pEntry->dwSlot = 0xFF;
    }
    return pEntry;
}

// CMakeStuff has no virtual destructor: the binary frees the make-stuff objects with j__free and
// leaks the names of CMakeStuff_ResolveMaterial. That object, the only one with members to
// destroy, is deleted through its own type.
inline void FreeMakeStuff(CMakeStuff* pMakeStuff)
{
    CMakeStuff_ResolveMaterial* pResolve = dynamic_cast<CMakeStuff_ResolveMaterial*>(pMakeStuff);
    if (pResolve)
    {
        delete pResolve;
        return;
    }
    operator delete(pMakeStuff);
}

// sub_50A1B0 / sub_50A460: the object of a kind (NULL for another kind; the callers assert).
CMakeStuff* CreateMakeStuff(CGObjPC* pPC, BYTE byKind)
{
    if (byKind == MAKESTUFF_KIND_RESOLVE_MATERIAL)
        return new CMakeStuff_ResolveMaterial(pPC);
    if (byKind == MAKESTUFF_KIND_COMPOUND)
        return new CMakeStuff_Compound(pPC);
    return NULL;
}

// sub_5085D0 / sub_50A740 (slot 1 of the resolve objects): the rondo stacks of the code name
// in the inventory (slots 13 up to the inventory size, inclusive) go to vec22.
WORD CollectRondo(CGObjPC* pPC, const char* pszCodeName)
{
    MakeStuffStacks& vecRondo = GetRondoStacks(pPC);
    vecRondo.erase(vecRondo.begin(), vecRondo.end());
    int nLast = pPC->m_Inventory.m_nSize;
    for (int nSlot = 13; nSlot <= nLast; ++nSlot)
    {
        CGItem* pItem = pPC->GetInventoryItem(nSlot);
        if (!pItem)
            continue;
        if (IsRondoType(GetTypeID(pItem)) && StrEqualNoCase(pItem->GetCodeName(), pszCodeName))
        {
            PC_MAKESTUFF_ENTRY entry;
            entry.dwSlot = nSlot;
            entry.dw4 = (DWORD_PTR)pItem;
            entry.dw8 = pItem->GetStockCount();
            GetRondoStacks(pPC).push_back(entry);
        }
    }
    return GetRondoStacks(pPC).size() ? 1 : MAKESTUFF_ERR_ITEM;
}

// sub_508800 / sub_50AA50: every rondo stack with a count is still a rondo of the code name and
// they hold at least dwNeeded.
BOOL CheckRondoStacks(CGObjPC* pPC, const char* pszCodeName, DWORD dwNeeded)
{
    DWORD dwHave = 0;
    MakeStuffStacks& vecRondo = GetRondoStacks(pPC);
    for (MakeStuffStacks::iterator it = vecRondo.begin(); it != vecRondo.end(); ++it)
    {
        DWORD dwCount = it->dw8;
        CGItem* pItem = (CGItem*)it->dw4;
        if (!dwCount)
            continue;
        if (!pItem)
        {
            BSAssertFail();
            return FALSE;
        }
        if (!IsRondoType(GetTypeID(pItem)))
            return FALSE;
        if (!StrEqualNoCase(pItem->GetCodeName(), pszCodeName))
            return FALSE;
        dwHave += dwCount;
    }
    return dwHave >= dwNeeded;
}

// sub_508F20 / sub_50BD30 (after the check): dwNeeded rondos are deleted, stack by stack (an
// emptied stack forgets its item).
BOOL DeleteRondo(CGObjPC* pPC, DWORD dwNeeded)
{
    DWORD dwResult = 0;
    MakeStuffStacks& vecRondo = GetRondoStacks(pPC);
    for (MakeStuffStacks::iterator it = vecRondo.begin(); it != vecRondo.end(); ++it)
    {
        DWORD dwCount = it->dw8;
        if (!dwCount)
            continue;
        if (dwNeeded < dwCount)
        {
            pPC->DelItem_EXT(0, (BYTE)it->dwSlot, dwNeeded, (DWORD_PTR)&dwResult, 4, 0);
            if ((WORD)dwResult == 1)
            {
                it->dw8 -= dwNeeded;
                return TRUE;
            }
            BSAssertFail();
            return FALSE;
        }
        pPC->DelItem_EXT(0, (BYTE)it->dwSlot, dwCount, (DWORD_PTR)&dwResult, 4, 0);
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            return FALSE;
        }
        dwNeeded -= it->dw8;
        it->dw4 = 0;
        it->dw8 = 0;
        if (!dwNeeded)
            return TRUE;
    }
    return TRUE;
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// MagParamCodeList

MagParamCodeList::MagParamCodeList()
{
    // sub_508350: the codes in this order (an index is what the logs keep).
    static const DWORD s_adwCode[32] =
    {
        0x00737472, 0x00696E74, 0x61746861, 0x736F6C69, 0x6C75636B, 0x0000667A, 0x00006573,
        0x00006275, 0x00007073, 0x00007A62, 0x64757261, 0x6E726570, 0x7265696E, 0x64757275,
        0x00006872, 0x6576626C, 0x65766372, 0x00006572, 0x00006870, 0x00006D70, 0x61737472,
        0x00726570, 0x00637269, 0x00627269, 0x68706D70, 0x72737469, 0x72637369, 0x72646969,
        0x72736C69, 0x72666569, 0x756D6475, 0x00617065,
    };
    m_vecCode.clear();
    for (int i = 0; i < 32; ++i)
        m_vecCode.push_back(s_adwCode[i]);
}

BYTE MagParamCodeList::IndexOf(DWORD dwCode)
{
    size_t nIndex = 0;
    size_t nSize = m_vecCode.size();
    if (nSize)
    {
        do
        {
            if (m_vecCode.at(nIndex) == dwCode)
                return (BYTE)nIndex;
        }
        while (++nIndex < nSize);
    }
    BSAssertFail();
    return 0;
}

// ---------------------------------------------------------------------------------------------
// CMakeStuff

BOOL CMakeStuff::HasEmptySlot()
{
    DWORD dwOut = 0;
    return m_pPC->FindEmptySlotNum(0, (DWORD_PTR)&dwOut) != 0;
}

// ---------------------------------------------------------------------------------------------
// CMakeStuff_ResolveMaterial

C_ASSERT(sizeof(MAKESTUFF_RONDO_LOG) == 0x88);

C_ASSERT(FIELD_OFFSET(CMakeStuff_ResolveMaterial, m_Log) == 0x08);

C_ASSERT(FIELD_OFFSET(CMakeStuff_ResolveMaterial, m_dwCount) == 0x90);

C_ASSERT(sizeof(CMakeStuff_ResolveMaterial) == 0x94);

// The counts, the reference ID and the rondo count are zeroed; m_dwCount is not set.
CMakeStuff_ResolveMaterial::CMakeStuff_ResolveMaterial(CGObjPC* pPC)
    : CMakeStuff(pPC)
{
    m_Log.adwCount[0] = 0;
    m_Log.adwCount[1] = 0;
    m_Log.adwCount[2] = 0;
    m_Log.adwCount[3] = 0;
    m_Log.dwRefObjID = 0;
    m_Log.dwRondo = 0;
}

WORD CMakeStuff_ResolveMaterial::AddItem(CGItem* pItem, BYTE bySlot)
{
    if (!pItem)
        return MAKESTUFF_ERR_ITEM;
    PC_MAKESTUFF_ENTRY* pEntry = NewEntry();
    WORD wTypeID;
    // The refused item frees the new entry (the binary leaks it).
    if (!RefTypeID_Is_3_3_11_4(((CGObj*)pItem)->GetTID(&wTypeID)))
    {
        operator delete(pEntry);
        return MAKESTUFF_ERR_ITEM;
    }
    pEntry->dwSlot = bySlot;
    pEntry->dw4 = (DWORD_PTR)pItem;
    pEntry->dw8 = pItem->GetStockCount();
    AddEntry(m_pPC, pEntry);
    return 1;
}

WORD CMakeStuff_ResolveMaterial::Prepare()
{
    return CollectRondo(m_pPC, RONDO_CODE_NAME);
}

BOOL CMakeStuff_ResolveMaterial::HasEnoughRondo(CGItem* pItem, DWORD* pdwNeeded)
{
    if (!pItem)
        return FALSE;
    DWORD dwNeeded = m_dwCount * (pItem->GetRefPrice() / 1000 + 1);
    *pdwNeeded = dwNeeded;
    DWORD dwHave = 0;
    MakeStuffStacks& vecRondo = GetRondoStacks(m_pPC);
    for (MakeStuffStacks::iterator it = vecRondo.begin(); it != vecRondo.end(); ++it)
    {
        if (it->dw8)
            dwHave += it->dw8;
    }
    return dwHave >= dwNeeded;
}

BOOL CMakeStuff_ResolveMaterial::CheckRondo(DWORD dwNeeded)
{
    return CheckRondoStacks(m_pPC, RONDO_CODE_NAME, dwNeeded);
}

// Each material takes count * Params[i].Param: above a full stack it needs that many more
// slots, below a full stack it fits an existing stack (a free slot less needed); the inventory
// needs 4 plus the extra stacks.
BOOL CMakeStuff_ResolveMaterial::HasRoomForMaterials(CGItem* pItem)
{
    if (!pItem)
        return FALSE;
    DWORD dwOut = 0;
    BYTE byFree = m_pPC->FindEmptySlotNum(0, (DWORD_PTR)&dwOut);
    BYTE byNeeded = 4;
    for (int i = 0; ; )
    {
        std::string strCodeName(CGItem::GetRefParamDesc(i, (CGObj*)pItem));
        const RefObjItem* pRef = FindRefItem(strCodeName);
        if (!pRef)
        {
            BSAssertFail();
            return FALSE;
        }
        DWORD dwTotal = m_dwCount * GetItemParam(pItem, i);
        DWORD dwMaxStack = pRef->MaxStack;
        if (dwTotal > dwMaxStack)
        {
            byNeeded += (BYTE)(dwTotal / dwMaxStack);
        }
        else if (dwTotal < dwMaxStack)
        {
            if (m_pPC->FindStackSlotByCodeName(strCodeName.c_str(), dwTotal) != 0xFF)
                ++byFree;
        }
        if (++i >= 4)
            return byFree >= byNeeded;
    }
}

// Full stacks first, then the rest (0 for a material without count is still added).
BOOL CMakeStuff_ResolveMaterial::AddMaterials(CGItem* pItem, DWORD dwSlot)
{
    if (!pItem)
        return FALSE;
    DWORD dwResult = 0;
    m_Log.dwRefObjID = pItem->GetRefObjID();
    for (int i = 0; i < 4; ++i)
    {
        std::string strCodeName(CGItem::GetRefParamDesc(i, (CGObj*)pItem));
        if (strCodeName.empty())
            return FALSE;
        const RefObjItem* pRef = FindRefItem(strCodeName);
        if (!pRef)
        {
            BSAssertFail();
            return FALSE;
        }
        DWORD dwTotal = GetItemParam(pItem, i) * m_dwCount;
        m_Log.adwCount[i] = dwTotal;
        m_Log.astrName[i].assign(strCodeName.c_str() + 25);
        DWORD dwMaxStack = pRef->MaxStack;
        if (dwTotal > dwMaxStack)
        {
            for (;;)
            {
                m_pPC->AddItem_EXT(0, strCodeName.c_str(), dwMaxStack, &dwResult, 4, 0, 0, 0, 0,
                                   0, 0, 0);
                if ((WORD)dwResult != ADD_ITEM_DONE && (WORD)dwResult != ADD_ITEM_DONE_2)
                {
                    BSAssertFail();
                    return FALSE;
                }
                dwMaxStack = pRef->MaxStack;
                dwTotal -= dwMaxStack;
                if (dwTotal <= dwMaxStack)
                    break;
            }
        }
        m_pPC->AddItem_EXT(0, strCodeName.c_str(), dwTotal, &dwResult, 4, 0, 0, 0, 0, 0, 0, 0);
        if ((WORD)dwResult != ADD_ITEM_DONE && (WORD)dwResult != ADD_ITEM_DONE_2)
        {
            BSAssertFail();
            return FALSE;
        }
    }
    m_pPC->DelItem_EXT(0, dwSlot, m_dwCount, (DWORD_PTR)&dwResult, 4, 0);
    if ((WORD)dwResult == 1)
        return TRUE;
    BSAssertFail();
    return FALSE;
}

BOOL CMakeStuff_ResolveMaterial::ConsumeRondo(DWORD dwNeeded)
{
    if (!CheckRondo(dwNeeded))
        return FALSE;
    return DeleteRondo(m_pPC, dwNeeded);
}

// The first item of the request with a count left is resolved (a 3-3-11-4 into its
// materials; the rondos are consumed for any item).
WORD CMakeStuff_ResolveMaterial::Execute()
{
    DWORD dwNeeded = 0;
    MakeStuffItems& vecItems = GetItems(m_pPC);
    size_t i;
    for (i = 0; ; ++i)
    {
        if (i >= vecItems.size())
            return 2;
        if (vecItems[i]->dw8)
            break;
    }
    CGItem* pItem = (CGItem*)vecItems.at(i)->dw4;
    DWORD dwSlot = vecItems.at(i)->dwSlot;
    if (!pItem)
    {
        BSAssertFail();
        return 2;
    }
    m_dwCount = pItem->GetStockCount();
    if (!HasEnoughRondo(pItem, &dwNeeded))
        return MAKESTUFF_ERR_RONDO;
    GetItems(m_pPC).at(i)->dw8 = 0;
    WORD wTypeID;
    if (RefTypeID_Is_3_3_11_4(((CGObj*)pItem)->GetTID(&wTypeID)))
    {
        if (!HasRoomForMaterials(pItem))
            return MAKESTUFF_ERR_INVENTORY_FULL;
        if (!AddMaterials(pItem, dwSlot))
            return 2;
    }
    if (!ConsumeRondo(dwNeeded))
        return 2;
    m_Log.dwRondo = dwNeeded;
    GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_RESOLVE, 0xFF, 0xFF, m_dwCount, 0,
                                        (CGItem*)&m_Log, m_Log.astrName, 0);
    CMsg* pMsg = m_pPC->AllocMsgForPeer(MSG_MAKESTUFF_ACK);
    DWORD dwCount = m_dwCount;
    BYTE byResult = 1;
    BYTE byOp = 2;
    BYTE bySlot = (BYTE)dwSlot;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&byOp, 1);
    pMsg->WriteBytes(&bySlot, 1);
    pMsg->WriteBytes(&dwCount, 4);
    m_pPC->SendMsgToPeer(pMsg);
    return 1;
}

// A 3-3-11-4 not yet in the request.
WORD CMakeStuff_ResolveMaterial::CheckItem(CGItem* pItem, int nIndex, BYTE bySlot)
{
    if (!pItem)
        return 2;
    WORD wTypeID;
    if (!RefTypeID_Is_3_3_11_4(((CGObj*)pItem)->GetTID(&wTypeID)))
        return 2;
    MakeStuffItems& vecItems = GetItems(m_pPC);
    for (MakeStuffItems::iterator it = vecItems.begin(); it != vecItems.end(); ++it)
    {
        if ((*it)->dwSlot == bySlot)
            return 2;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------
// CMakeStuff_Compound

// The recipe (3-3-11-3) only as the first item, the materials (3-3-11-5) only behind one.
WORD CMakeStuff_Compound::AddItem(CGItem* pItem, BYTE bySlot)
{
    if (!pItem)
        return MAKESTUFF_ERR_ITEM;
    BOOL bRecipe = FALSE;
    WORD wTypeID;
    // The entry is made after the checks (the binary makes it first and leaks it on a refusal).
    if (RefTID_Is_3_3_11_3(*((CGObj*)pItem)->GetTID(&wTypeID)))
    {
        if (GetItems(m_pPC).size())
            return MAKESTUFF_ERR_ITEM;
        bRecipe = TRUE;
    }
    if (RefTypeID_Is_3_3_11_5(((CGObj*)pItem)->GetTID(&wTypeID)))
    {
        if (!GetItems(m_pPC).size())
            return MAKESTUFF_ERR_ITEM;
    }
    else if (!bRecipe)
    {
        return MAKESTUFF_ERR_ITEM;
    }
    PC_MAKESTUFF_ENTRY* pEntry = NewEntry();
    pEntry->dwSlot = bySlot;
    pEntry->dw4 = (DWORD_PTR)pItem;
    pEntry->dw8 = pItem->GetStockCount();
    AddEntry(m_pPC, pEntry);
    return 1;
}

// 0x506380 (ReturnConst_1_2, the Slot05 body of the enchant classes).
WORD CMakeStuff_Compound::Prepare()
{
    return 1;
}

// Each of the four materials needs an item of the request (from the second on) with its code
// name and at least the recipe's count; a matching name with too few is passed over.
BOOL CMakeStuff_Compound::CheckMaterials()
{
    CGItem* pRecipe = (CGItem*)GetItems(m_pPC).at(0)->dw4;
    if (!pRecipe)
        return FALSE;
    WORD wTypeID;
    if (!RefTID_Is_3_3_11_3(*((CGObj*)pRecipe)->GetTID(&wTypeID)))
        return FALSE;
    int nFound = 0;
    BOOL bResult = FALSE;
    for (int nParam = 0; nParam < 4; ++nParam)
    {
        std::string strCodeName(CGItem::GetRefParamDesc(nParam, (CGObj*)pRecipe));
        if (strCodeName.empty())
            return FALSE;
        if (!FindRefItem(strCodeName))
        {
            BSAssertFail();
            return FALSE;
        }
        DWORD dwCount = GetItemParam(pRecipe, nParam);
        for (size_t i = 1; i < GetItems(m_pPC).size(); ++i)
        {
            CGItem* pItem = (CGItem*)GetItems(m_pPC)[i]->dw4;
            if (!pItem)
                return FALSE;
            if (StrEqualNoCase(strCodeName.c_str(), pItem->GetCodeName()))
            {
                if (dwCount <= GetItems(m_pPC).at(i)->dw8)
                {
                    ++nFound;
                    break;
                }
            }
        }
        bResult = TRUE;
    }
    if (nFound != 4)
        return FALSE;
    return bResult;
}

// A material without a matching item keeps slot 0 and is deleted from there.
BOOL CMakeStuff_Compound::ConsumeMaterials()
{
    DWORD dwResult = 0;
    DWORD adwCount[4] = { 0 };
    DWORD adwSlot[4] = { 0 };
    CGItem* pRecipe = (CGItem*)GetItems(m_pPC).at(0)->dw4;
    if (!pRecipe)
        return FALSE;
    for (int nParam = 0; nParam < 4; ++nParam)
    {
        std::string strCodeName(CGItem::GetRefParamDesc(nParam, (CGObj*)pRecipe));
        if (strCodeName.empty())
            return FALSE;
        if (!FindRefItem(strCodeName))
        {
            BSAssertFail();
            return FALSE;
        }
        DWORD dwCount = GetItemParam(pRecipe, nParam);
        adwCount[nParam] = dwCount;
        size_t i;
        for (i = 1; ; ++i)
        {
            if (i >= GetItems(m_pPC).size())
                break;
            CGItem* pItem = (CGItem*)GetItems(m_pPC)[i]->dw4;
            if (!pItem)
            {
                BSAssertFail();
                return FALSE;
            }
            if (StrEqualNoCase(strCodeName.c_str(), pItem->GetCodeName()))
                break;
        }
        if (i >= GetItems(m_pPC).size())
            continue;
        adwSlot[nParam] = GetItems(m_pPC).at(i)->dwSlot;
        // The last argument 1: only a test of the delete.
        m_pPC->DelItem_EXT(0, (BYTE)adwSlot[nParam], dwCount, (DWORD_PTR)&dwResult, 4, 1);
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            return FALSE;
        }
    }
    for (int k = 0; k < 4; ++k)
    {
        m_pPC->DelItem_EXT(0, (BYTE)adwSlot[k], adwCount[k], (DWORD_PTR)&dwResult, 4, 0);
        if ((WORD)dwResult != 1)
        {
            BSAssertFail();
            return FALSE;
        }
    }
    m_pPC->DelItem_EXT(0, (BYTE)GetItems(m_pPC).at(0)->dwSlot, 1, (DWORD_PTR)&dwResult, 4, 0);
    if ((WORD)dwResult == 1)
        return TRUE;
    BSAssertFail();
    return FALSE;
}

BOOL CMakeStuff_Compound::CreateResult()
{
    CGItem* pRecipe = (CGItem*)GetItems(m_pPC).at(0)->dw4;
    if (!pRecipe)
        return FALSE;
    const RefObjItem* pRecipeRef = GetRefItem(pRecipe);
    std::string strCodeName(pRecipeRef ? pRecipeRef->Params[4].Desc.c_str() : NULL);
    if (strCodeName.empty())
        return FALSE;
    const RefObjItem* pRef = FindRefItem(strCodeName);
    if (!pRef)
    {
        BSAssertFail();
        return FALSE;
    }
    DWORD dwResult = 0;
    // The original pushes a DWORD whose low byte only is set.
    BYTE byParam = 0;
    if (InstanceItem_IsTypeID(pRef->TypeID, 3, 11, 1) ||
        InstanceItem_IsTypeID(pRef->TypeID, 3, 11, 2))
        byParam = PickParamByte(pRef);
    BYTE bySlot = m_pPC->m_Inventory.FindFirstEmptySlot(13);
    m_pPC->AddItem_EXT(0, strCodeName.c_str(), 1, &dwResult, 0, 0, 0, 0, 0, 1, byParam, 0);
    if ((WORD)dwResult != ADD_ITEM_DONE && (WORD)dwResult != ADD_ITEM_DONE_2)
    {
        BSAssertFail();
        return FALSE;
    }
    CGItem* pItem = m_pPC->GetInventoryItem(bySlot);
    if (!Util_StrCmpNoCase(pItem->GetCodeName(), strCodeName.c_str()))
    {
        DWORD dwRefObjID = pRecipe->GetRefObjID();
        GetSingleton_CLogBuilder()->LogItem(m_pPC, NULL, LOG_ITEM_COMPOUND, bySlot, 0xFF,
                                            dwRefObjID, 0, NULL, NULL, 0);
    }
    if (ConsumeMaterials())
        return TRUE;
    BSAssertFail();
    return FALSE;
}

WORD CMakeStuff_Compound::Execute()
{
    if (!CheckMaterials())
        return MAKESTUFF_ERR_MATERIAL;
    if (!HasEmptySlot())
        return MAKESTUFF_ERR_INVENTORY_FULL;
    if (!CreateResult())
        return 2;
    --GetItems(m_pPC).at(0)->dw8;
    CMsg* pMsg = m_pPC->AllocMsgForPeer(MSG_MAKESTUFF_ACK);
    DWORD dwCount = 1;
    BYTE bySlot = (BYTE)GetItems(m_pPC).at(0)->dwSlot;
    BYTE byOp = 2;
    BYTE byResult = 1;
    pMsg->WriteBytes(&byResult, 1);
    pMsg->WriteBytes(&byOp, 1);
    pMsg->WriteBytes(&bySlot, 1);
    pMsg->WriteBytes(&dwCount, 4);
    m_pPC->SendMsgToPeer(pMsg);
    return 1;
}

// The first item must be a recipe, the others materials.
WORD CMakeStuff_Compound::CheckItem(CGItem* pItem, int nIndex, BYTE bySlot)
{
    WORD wTypeID;
    const WORD* pwTypeID = ((CGObj*)pItem)->GetTID(&wTypeID);
    if (nIndex)
    {
        if (!RefTypeID_Is_3_3_11_5(pwTypeID))
            return 2;
    }
    else if (!RefTID_Is_3_3_11_3(*pwTypeID))
    {
        return 2;
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------

BYTE CMakeStuff::PickParamByte(const RefObjItem* pRef)
{
    if (!pRef)
        return 0;
    DWORD dwParam = pRef->Params[1].Param;
    std::vector<BYTE> vecBytes;
    for (int nShift = 0; nShift < 32; nShift += 8)
    {
        BYTE by = (BYTE)((dwParam & (0xFFu << nShift)) >> nShift);
        if (by)
            vecBytes.push_back(by);
    }
    if (vecBytes.empty())                       // a Params[1] of 0
        return 0;
    size_t nPick = rand() % vecBytes.size();
    return vecBytes.at(nPick);
}

// ---------------------------------------------------------------------------------------------
// The requests

void CGObjPC::OnMakeStuffReq(CMsg* pMsg)
{
    if (pMsg->ReadForwardOnly<BYTE>() == 2)
    {
        if (m_MakeStuff.dw02 != 1)
        {
            BYTE byKind = pMsg->ReadForwardOnly<BYTE>();
            StartMakeStuff(byKind, pMsg);
        }
        return;
    }
    m_MakeStuff.Reset();
    SetCharacterState(CHAR_STATE_MAKESTUFF, 0);
    CMsg* pAns = AllocMsgForPeer(MSG_MAKESTUFF_ACK);
    BYTE byOp = 1;
    BYTE byResult = 1;
    pAns->WriteBytes(&byResult, 1);
    pAns->WriteBytes(&byOp, 1);
    SendMsgToPeer(pAns);
}

// Kind 1 has one step per item (the character state only for more than one), kind 2 one.
void CGObjPC::StartMakeStuff(BYTE byKind, CMsg* pMsg)
{
    CMakeStuff* pMakeStuff = NULL;
    if (byKind == MAKESTUFF_KIND_RESOLVE_MATERIAL || byKind == MAKESTUFF_KIND_COMPOUND)
        pMakeStuff = CreateMakeStuff(this, byKind);
    else
        BSAssertFail();
    if (!pMakeStuff)
    {
        pMsg->SkipRemaining();
        return;
    }
    BYTE byCount = pMsg->ReadForwardOnly<BYTE>();
    DWORD dwSteps = byCount;
    WORD wResult;
    if (byKind == MAKESTUFF_KIND_COMPOUND)
        dwSteps = 1;
    else if (byCount > 1)
        SetCharacterState(CHAR_STATE_MAKESTUFF, 1);
    if (!byCount)
    {
        wResult = MAKESTUFF_ERR_NO_COUNT;
        goto Fail;
    }
    if (byKind == MAKESTUFF_KIND_RESOLVE_MATERIAL)
    {
        wResult = pMakeStuff->Prepare();
        if (wResult != 1)
            goto Fail;
    }
    for (int i = 0; i < (int)byCount; ++i)
    {
        BYTE bySlot = pMsg->ReadForwardOnly<BYTE>();
        if ((BYTE)(bySlot - 13) > 0x62)
        {
            wResult = MAKESTUFF_ERR_INVALID_SLOT;
            goto Fail;
        }
        CGItem* pItem = GetInventoryItem(bySlot);
        if (!pItem)
        {
            wResult = 3;
            goto Fail;
        }
        if (pMakeStuff->CheckItem(pItem, i, bySlot) == 2)
        {
            wResult = MAKESTUFF_ERR_ITEM;
            goto Fail;
        }
        wResult = pMakeStuff->AddItem(pItem, bySlot);
        if (wResult != 1)
            goto Fail;
    }
    wResult = pMakeStuff->Execute();
    if (wResult != 1)
        goto Fail;
    {
        PC_MAKESTUFF_STATE& state = m_MakeStuff;
        state.by01 = byKind;
        state.dw02 = 1;
        state.dw06 = 0;
        state.dw0E = 1;
        state.dw0A = dwSteps;
        if (dwSteps == 1)
            state.Reset();
    }
    FreeMakeStuff(pMakeStuff);
    return;

Fail:
    m_MakeStuff.Reset();
    SetCharacterState(CHAR_STATE_MAKESTUFF, 0);
    FreeMakeStuff(pMakeStuff);
    SendError(MSG_MAKESTUFF_ACK, wResult);
}

void CGObjPC::ContinueMakeStuff()
{
    PC_MAKESTUFF_STATE& state = m_MakeStuff;
    CMakeStuff* pMakeStuff = NULL;
    WORD wResult;
    if (state.by01 == MAKESTUFF_KIND_RESOLVE_MATERIAL || state.by01 == MAKESTUFF_KIND_COMPOUND)
        pMakeStuff = CreateMakeStuff(this, state.by01);
    else
        BSAssertFail();
    if (!pMakeStuff)
    {
        wResult = 2;
        goto Fail;
    }
    wResult = pMakeStuff->Execute();
    if (wResult != 1)
        goto Fail;
    {
        BOOL bDone = ++state.dw0E == state.dw0A;
        state.dw06 = 0;
        if (bDone)
        {
            state.Reset();
            SetCharacterState(CHAR_STATE_MAKESTUFF, 0);
        }
    }
    FreeMakeStuff(pMakeStuff);
    return;

Fail:
    state.Reset();
    SetCharacterState(CHAR_STATE_MAKESTUFF, 0);
    if (pMakeStuff)
        FreeMakeStuff(pMakeStuff);
    // The error goes out as 0x3156, not as the 0xB155 of the request.
    SendError(MSG_MAKESTUFF_STEP_ERR, wResult);
}
