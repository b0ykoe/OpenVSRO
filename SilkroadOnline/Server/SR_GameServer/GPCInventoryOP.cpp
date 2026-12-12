#include "SR_GameServer/GPCInventoryOP.h"

#include "ServerCommon/ReferenceData.h"            // CReferenceData

#include <stdlib.h>

#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "SR_GameServer/GameExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GObjChar.h"                // CGCharSkillBlock::RemoveItemResists
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/ParamKeeper.h"

C_ASSERT(FIELD_OFFSET(CGPCInventoryOP, m_bInUse) == 0x08);

// sub_4BC8B0 / sub_4BC970 / sub_4BCA70 (the pool), CGPCInventoryOP::vf44 (0x4BAFF0).
GSTORAGEOP_IMPLEMENT_POOL(CGPCInventoryOP)

// CGPCInventoryOP::vf25 (0x4BB460): with a penalty, first a random equipment slot (the
// weapon, the shield / arrows and the earrings are re-rolled to 0 .. 5); else (or when that
// item cannot drop) a random occupied bag slot. 0xFF when nothing can drop.
BYTE CGPCInventoryOP::RandomSelectNonEmptySlotForDeathPenalty(CGStorage* pStorage, DWORD dwArg)
{
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    int nSlot;
    if ((int)dwArg > 0)
    {
        nSlot = rand() % 13;
        if (nSlot == 6 || nSlot == 8 ||
            (nSlot == 7 && vecSlots.at(7) && GObj_Cast(vecSlots.at(nSlot))->IsBullet()))
            nSlot = rand() % 6;
        if (CGStorage::IsMovableItem(vecSlots.at(nSlot)) == 1)
            return (BYTE)nSlot;
    }
    int nCount = pStorage->m_nSize;
    int nItems = CountItem(pStorage, 13, -1, 1);
    if (!nItems)
        return 0xFF;
    int nPick = rand() % nItems + 1;
    int nFound = 0;
    for (nSlot = 13; nSlot < nCount; ++nSlot)
    {
        if (vecSlots.at(nSlot))
            ++nFound;
        if (nFound == nPick)
        {
            if (!CGStorage::IsMovableItem(vecSlots.at(nSlot)))
                return 0xFF;
            return (BYTE)nSlot;
        }
    }
    BSAssertFail();
    return 0xFF;
}

// sub_4BC070
BOOL CGPCInventoryOP::CanStoreThisItem(CGStorage* pStorage, CGItem* pItem)
{
    return CanStoreNonSpecialty(pItem);
}

// CGPCInventoryOP::vf31 (0x4BB3E0)
void CGPCInventoryOP::RefreshEquipParamEntryForPC(CGStorage* pStorage, DWORD dwArg)
{
    pStorage->RefreshEquipParamEntry(dwArg, GSTORAGEOP_EQUIP_SLOTS, false);
}

// CGPCInventoryOP::vf33 (0x4BB020): every item of the equipment slots is checked; the first
// that fails is asserted and logged.
BOOL CGPCInventoryOP::CheckEquipsetIntegrity(CGStorage* pStorage)
{
    if (!pStorage->GetOwner() || pStorage->GetType() == -1)
        return 0;
    std::vector<CGItem*>& vecSlots = pStorage->GetSlots();
    for (int i = 0; i < GSTORAGEOP_EQUIP_SLOTS; ++i)
    {
        CGItem* pItem = vecSlots.at(i);
        if (!pItem)
            continue;
        CGObj* pOwner = pStorage->GetOwner();
        CGObj* pObj = GObj_Cast(pItem);
        if (!pObj->IsEquip())
        {
            if (pObj->IsBullet() == 1 && i == 7)
                continue;
            BSAssertFail();
            LogIntegrity(
                "Item is neither Equip nor Bullet! [Char: %s, Slot: %d, Item: %s]",
                pObj->GetCodeName(), i, pOwner);
            return 0;
        }
        if (pObj->IsEquip())
        {
            BYTE byReqGender =
                static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj)->ReqGender;
            if (byReqGender != pOwner->GetGender() &&
                static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj)->ReqGender != 2)
            {
                BSAssertFail();
                LogIntegrity("What ther hell!! Equiped wrong sexual Item (ri-soo?)!! "
                             "[Char: %s, Slot: %d, Item: %s]",
                             pObj->GetCodeName(), i, pOwner);
                return 0;
            }
        }
        if (pObj->IsAvatarItem() == 1)
        {
            BSAssertFail();
            LogIntegrity(
                "What ther hell!! Equiped Avatar Item!! [Char: %s, Slot: %d, Item: %s]",
                pObj->GetCodeName(), i, pOwner);
            return 0;
        }
        CInstanceItem* pRecord = pItem->GetRecord();
        const RefObjCommon* pRefObj = (const RefObjCommon*)(const BYTE*)GetSingleton_CGameReferenceData()->FindRefObj(pRecord->RefItemID);
        if (pRecord->m_pRefObj != pRefObj)
        {
            BSAssertFail();
            LogIntegrity("What the hell! RefObject Pointer is different each other!!! "
                         "[Char: %s, Slot: %d, Item: %s]",
                         pObj->GetCodeName(), i, pOwner);
            return 0;
        }
        if (!pRefObj)
            BSAssertFail();
        WORD wTypeID = pRefObj->TypeID;
        if (!RefTypeID_Is(wTypeID, 0, 3, 1) && !TypeID_Is3_3_4(&wTypeID))
        {
            BSAssertFail();
            LogIntegrity("Neither Equip nor Bullet is set!! (we checked validity..)"
                         "[Char: %s, Slot: %d, Item: %s]",
                         pRefObj->CodeName128.c_str(), i, pOwner);
            return 0;
        }
        wTypeID = pRefObj->TypeID;
        if (RefObjTID_IsItemEtcType13(wTypeID) == 1)
        {
            BSAssertFail();
            LogIntegrity("Equiped Avatar Item!! (we checked validity..)"
                         "[Char: %s, Slot: %d, Item: %s]",
                         pRefObj->CodeName128.c_str(), i, pOwner);
            return 0;
        }
        if (pItem->CheckEquipSlot((CGObjPC*)pOwner, (BYTE)i) == 0x180E)
        {
            BSAssertFail();
            LogIntegrity("Equiped already but CanBeEquipedAt() failed!! !"
                         "[Char: %s, Slot: %d, Item: %s]",
                         pObj->GetCodeName(), i, pOwner);
            return 0;
        }
        if (pItem->GetRecord()->OptLevel > 0xFA)
        {
            BSAssertFail();
            int nOptLevel = pItem->GetRecord()->OptLevel;
            const char* pszItem = pObj->GetCodeName();
            LogPrintf(0x2000000,
                      "Item OptLevel is invalid!!![Char: %s, Slot: %d, Item: %s, OptLevel: %d]",
                      pOwner->GetCharName(), i, pszItem, nOptLevel);
            return 0;
        }
    }
    return 1;
}

// CGPCInventoryOP::vf39 (0x4BB580)
BOOL CGPCInventoryOP::AttachLinkedStorageToItem(CGStorage* pStorage, DWORD_PTR dwArg)
{
    return pStorage->AttachLinkedStorages((PCData*)dwArg, 13);
}

// CGPCInventoryOP::vf42 (0x4BB680): the equipped set items of the set get the OptLevel and
// are applied to the owner again; stops at the first that fails.
void CGPCInventoryOP::ApplySetItemOptLevel2ThisGroup(CGStorage* pStorage, DWORD_PTR dwArg1, 
                                                     DWORD dwArg2)
{
    for (int i = 0; i < GSTORAGEOP_EQUIP_SLOTS; ++i)
    {
        CGItem* pItem = pStorage->GetItem(i);
        if (!pItem || GObj_Cast(pItem)->IsEquip() != 1 || pItem->IsSetItem() != 1)
            continue;
        if ((int)dwArg1 !=
            static_cast<const RefObjItem*>(pItem->GetRecord()->m_pRefObj)->SetID)
            continue;
        ((CGItemEquip*)pItem)->UpdateStats((BYTE)dwArg2);
        static_cast<CGObjChar*>(pStorage->GetOwner())->m_Param.RemoveFromAllAndNotify(
            (DWORD_PTR)pItem);
        static_cast<CGObjChar*>(pStorage->GetOwner())->m_SkillBlock.RemoveItemResists(pItem);
        if (!RemoveParamKeeperItemEntry((CGItemEquip*)pItem,
                                        (CGObjPC*)pStorage->GetOwner()))
            return;
        if (((CGItemEquip*)pItem)->ApplyItemAbility(pStorage->GetOwner(), 1, 0)
            != 1)
            return;
    }
}

// CGPCInventoryOP::vf43 (0x4BB730)
void CGPCInventoryOP::UpdateRentItemInEquipSlot(CGStorage* pStorage)
{
    pStorage->UpdateRentItems(GSTORAGEOP_EQUIP_SLOTS);
}
