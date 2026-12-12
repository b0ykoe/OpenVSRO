#include <windows.h>
#include <map>
#include <string>
#include <vector>

#include "BSLib/BSDebug.h"
#include "BSNet/Msg.h"
#include "ServerFramework/ServerBody.h"
#include "ServerCommon/GuildCommon.h"
#include "ServerCommon/InstanceRecords.h"
#include "ServerCommon/RefDataObj.h"
#include "ServerCommon/RefDataShop.h"
#include "ServerCommon/ShardDB.h"
#include "SR_GameServer/AsyncQuery_CharDataLoader.h"
#include "SR_GameServer/AsyncQuery_ItemXChanger.h"
#include "SR_GameServer/AsyncQuery_Storage.h"
#include "SR_GameServer/InstanceItem.h"          // GameDBJob_Post, CGObjPC::GetRecord
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/FleaMarket.h"           // LogFile_AppendTimestampedLine, CGObjPC::NotifyIfBlocked, CGObj::SendToRegion
#include "SR_GameServer/GameExtern.h"           // g_pShopFactory, CGObjFactory::CreateNPC
#include "EngineCommon/EngineMath.h"
#include "SR_GameServer/GObjRelationMgr.h"
#include "SR_GameServer/GameServerExtern.h"
#include "SR_GameServer/GameWorldExtern.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GItemEquip.h"           // CGItem::IsAvatarPeriodValid
#include "SR_GameServer/GItemExpendable.h"      // GObjPC_GetGuild, GuildMember::GetSiegeAuthority
#include "SR_GameServer/GItemStorage.h"         // CGItem::IsMatchingExpendable
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/GPackageItem.h"          // CGShop
#include "SR_GameServer/GObjExtern.h"           // CGObjChar::Sub5237A0
#include "SR_GameServer/GObjNPCNPC.h"
#include "SR_GameServer/GObjPC.h"
#include "SR_GameServer/GObjPC_COSManager.h"    // CGObjPC::UpdateTraderState
#include "SR_GameServer/Object/GObjPC_MsgHandler.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/GStorageOP.h"
#include "SR_GameServer/GParamKeeper.h"
#include "SR_GameServer/Transaction.h"
#include "SR_GameServer/MainProcess.h"
#include "SR_GameServer/OpenMarketAgent.h"           // CGame::RemoveObject
#include "SR_GameServer/Party.h"             // CParty (m_pParty->m_listMember)
#include "SR_GameServer/TradeMgr.h"

#include <string.h>
#include "ServerFramework/ServerDataExtern.h"
#include "ServerCommon/ByteStream.h"
#include "SR_GameServer/AsyncQuery_Trijob.h"
#include "SR_GameServer/Game.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/SiegeFortressMgr.h"
#include "NavMesh_new/RegionID.h"
#include "SR_GameServer/ShopAppFactory.h"       // CShopAppFactory
#include "SR_GameServer/TrijobMgr.h"
#include "BSLib/DB/Database.h"

// GObjPC_StorageManipulator.cpp: the storage operation handlers of a player (the members of
// g_apfnPCStorageOp, GObjPC_StorageOp.cpp) and their helpers: the moves inside and between the
// inventory, the equipment, the avatar inventory, the chest, the guild chest and the inventory
// of a pet, the pick-up and the drop, the shop, the trade and the gold operations. Each handler
// returns 1 on success, else the error code CGObjPC::StorageOperation answers with 0xB034.

// GObjPC_Trijob.cpp: the job (trader / hunter / thief) requests of a player at the job NPCs
// (part 42, 0xB0E1 .. 0xB0E6). The database work goes through AQ_Trijob (AQTrijob.h), its
// answers through GObjPC_Query.cpp.

// The shop applications of the game server are CGShop objects (CGShopAppGroup::CreateShopApp;
// GPackageItem.h: CheckAccess sub_617A30, BuyItem sub_618FE0, SellItem sub_6194E0).

namespace
{

const char s_szSourceFile[] =
    "D:\\WORK2005\\Source\\SilkroadOnline\\Server\\SR_GameServer\\GObjPC_StorageManipulator.cpp";

// The equipment slots before the inventory slots, the end of the inventory slots.
const BYTE SLOT_FIRST_INVENTORY = 13;

const BYTE SLOT_END_INVENTORY   = 0x70;

const BYTE SLOT_WEAPON          = 6;

const BYTE SLOT_SHIELD          = 7;

const BYTE SLOT_JOB             = 8;

const BYTE SLOT_NONE            = 0xFF;

// The NPC interactions of the chest and the guild chest.
const BYTE INTERACTION_CHEST        = 3;

const BYTE INTERACTION_GUILD_CHEST  = 15;

// The TypeID of the avatar attachment (3-1-13-3).
const WORD TYPEID_AVATAR_ATTACHMENT = 0x1EAC;

// RefPrice::SetCost of currency 0 inlined on the price block +0x88 of the update (a value of
// 0x7FFFFFFFFFFFFFFF or more is asserted, a second silk price is asserted and not set).
void StorageUpdate_SetGold(STORAGE_UPDATE* pUpdate, __int64 nGold)
{
    if (nGold >= 0x7FFFFFFFFFFFFFFFi64)
        BSAssertFail();
    if (RefPrice::GetCurrencyTypeTable()[0] == 3 &&
        ((const RefPrice*)&pUpdate->m_List)->GetSilkCost())
    {
        BSAssertFail();
        return;
    }
    pUpdate->m_List.nCount |= 1;
    pUpdate->m_List.anValue[0] = nGold;
}

// The fee of a chest deposit: at least 1, at most 10,000,000 (the clamped value is set again).
void StorageUpdate_ClampFee(STORAGE_UPDATE* pUpdate)
{
    __int64 nFee = pUpdate->m_List.anValue[0];
    if (nFee < 1)
        nFee = 1;
    else if (nFee >= 10000000)
        nFee = 10000000;
    StorageUpdate_SetGold(pUpdate, nFee);
}

// The NPC of the update's target ID that the player talks to must offer the interaction.
WORD CheckStorageNPC(CGObjPC* pPC, STORAGE_UPDATE* pUpdate, BYTE byInteraction)
{
    CGObjChar* pNPC = NULL;
    WORD wResult = pPC->FindInteractionNPC(&pNPC, pUpdate->m_dw0C);
    if (wResult != 1)
        return wResult;
    if (pNPC->m_setInteractionPerGObj.find(byInteraction) ==
        pNPC->m_setInteractionPerGObj.end())
        return 3;
    return 1;
}

// The 0x3041 notice of a job suit change (the change waits for its answer, 0x189B silences
// the storage answer).
WORD SendJobSuitChange(CGObjPC* pPC, STORAGE_UPDATE* pUpdate)
{
    pPC->SetStateByte13(1);
    pPC->m_StorageUpdate = *pUpdate;
    CMsg* pMsg = GameMsg_Alloc(0x3041);
    BYTE abyState[2] = { 0x02, 0x0A };
    BYTE byKind = 2;
    pMsg->WriteBytes(&pPC->m_dwGameID, 4);
    pMsg->WriteBytes(&byKind, 1);
    pMsg->WriteBytes(&abyState[0], 1);
    pMsg->WriteBytes(&abyState[1], 1);
    CGObj::SendToRegion(pPC, pMsg);
    return 0x189B;
}

// The InteractionAbuser.log line of an equipment change in a busy state.
void LogAbuser(const char* pszFunction, int nLine, CGObjPC* pPC)
{
    LogFile_AppendTimestampedLine("InteractionAbuser.log", "%s, %s, %d, %s", pszFunction,
                                  s_szSourceFile, nLine, pPC->GetCharName());
}

// A sub-update of the update (the player pointers copied) that moves an item of the
// inventory.
void InitSubUpdate(STORAGE_UPDATE* pSub, STORAGE_UPDATE* pUpdate)
{
    pSub->m_pPC = pUpdate->m_pPC;
    pSub->m_pPC2 = pUpdate->m_pPC2;
}

// The state byte +0x38 of the COS record of a summoner item: bit 1 set while the COS is out.
BOOL IsSummonerCOSOut(CGItem* pItem)
{
    CharData* pData = pItem->GetCharData();
    if (!pData)
        return FALSE;
    const CInstanceCOS* pRecord = (const CInstanceCOS*)pData->m_pRecord;
    return pRecord && (pRecord->State & 2);
}

// ---------------------------------------------------------------------------------------------
// The trader state (part 44)


const WORD MSG_TRADER_STATE         = 0x30E8;

// sub_523810 (player in esi, value pushed): 0x30E8 {value} to the player; slot 402 of its COS.
void SendTraderState(CGObjPC* pPC, BYTE byValue)
{
    CMsg* pMsg = pPC->AllocMsgForPeer(MSG_TRADER_STATE);
    pMsg->WriteBytes(&byValue, 1);
    pPC->SendMsgToPeer(pMsg);
    pPC->m_COSManager.SendOwnerState(4);
}

}  // namespace

// ---------------------------------------------------------------------------------------------
// Helpers

// sub_523650 (item in eax): the keeping fee of the reference object (asserted without one).
int CGItem::GetKeepingFee()
{
    const RefObjCommon* pRef = GetRecord()->m_pRefObj;
    if (!pRef)
        BSAssertFail();
    return pRef->KeepingFee;
}

// sub_5236C0 (item in eax): MaxContain of the reference object (asserted without one).
int CGItem::GetMaxContain()
{
    const RefObjCommon* pRef = GetRecord()->m_pRefObj;
    if (!pRef)
        BSAssertFail();
    return pRef->MaxContain;
}

// sub_523680 (item in esi): 1 for a weapon, a shield or a bullet.
int CGItem::IsHandEquip()
{
    if (IsWeapon())
        return 1;
    if (IsShield())
        return 1;
    int nResult = IsBullet();
    if (nResult)
        return 1;
    return nResult;
}

// sub_5236F0 (__fastcall, group in edx, index pushed; CShopAppGroup, ShopApp.h)
CShopApp* CShopAppGroup::GetShopApp(BYTE byIndex)
{
    if (byIndex >= m_vecShopApp.size())
        return NULL;
    return m_vecShopApp.at(byIndex);
}

// sub_523740 (group ID in ax, factory in ecx, index pushed; CShopAppFactory, ShopAppFactory.h)
CShopApp* CShopAppFactory::FindShopApp(WORD wGroupID, BYTE byIndex)
{
    // 0x5A2090 (named STL_tree_LowerBound_3 in the database) is a find.
    ShopAppGroupMap::iterator it = m_mapGroup.find(wGroupID);
    if (it == m_mapGroup.end())
        return NULL;
    return it->second->GetShopApp(byIndex);
}

BYTE CGObjChar::Sub5237A0(int nValue)
{
    if (nValue)
        return ((CGObjPC*)this)->GetTradeScaleLevel();
    return 0;
}

void CGObjPC::UpdateTraderState(int nMode, BYTE byFlag)
{
    CGObjPC* pPC = this;
    if (!nMode)
        return;
    BYTE byValue = pPC->Sub5237A0(nMode);
    if (byFlag == byValue)
        return;
    SendTraderState(pPC, byValue);
    if (byValue != 1 && pPC)
    {
        pPC->m_Trijob.SetSafeTradeStatus(0);
        pPC->SendTrijobState(0x40);
    }
}

// sub_523F70 (update in ebx; source, destination storage pushed): the item of slot +3 of the
// source storage goes to slot +4 of the destination (the first empty slot of it when that is
// taken: from 0 for the storage types 3 / 4 / 5, else from 13).
WORD CGStorage::MoveItemTo(STORAGE_UPDATE* pUpdate, CGStorage* pTo)
{
    if (pUpdate->m_bySrcSlot >= m_nSize || pUpdate->m_bySlot >= pTo->m_nSize)
        return 3;
    CGItem* pItem = GetItem(pUpdate->m_bySrcSlot);
    if (!pItem)
        return 0x1809;
    if (!pItem->HasID64())
        return 3;
    if (pItem->IsContainerSummonerItem() == 1 && IsSummonerCOSOut(pItem))
        return 0x18B2;
    if (pTo->GetItem(pUpdate->m_bySlot))
    {
        int nType = pTo->m_nType;
        int nFirst = (nType == 3 || nType == 4) ? 0 : 13;
        pUpdate->m_bySlot = pTo->FindFirstEmptySlot(nType != 5 ? nFirst : 0);
        if (pUpdate->m_bySlot == SLOT_NONE)
            return 0x1807;
        pTo->SetItem(pUpdate->m_bySlot, PopItem(pUpdate->m_bySrcSlot));
        return 1;
    }
    PopItem(pUpdate->m_bySrcSlot);
    pTo->SetItem(pUpdate->m_bySlot, pItem);
    return 1;
}

// sub_523960 (item out in ebx, update in edi; inventory, pet inventory pushed): the checks of
// a move between the inventory and the inventory of a silk pet (0x1A from the pet, 0x1B to
// it); a taken destination becomes the first empty slot.
WORD CGObjPC::CheckAlliedStorageMove(CGItem** ppItem, STORAGE_UPDATE* pUpdate,
                                     CGStorage* pInventory, CGStorage* pPetInventory)
{
    if (pUpdate->m_byOperation == 0x1A)
    {
        if (pUpdate->m_bySlot >= pInventory->m_nSize)
            return 2;
        if (pInventory->GetItem(pUpdate->m_bySlot))
        {
            pUpdate->m_bySlot = pInventory->FindFirstEmptySlot(13);
            if (pUpdate->m_bySlot == SLOT_NONE)
                return 0x1807;
        }
        *ppItem = pPetInventory->GetItem(pUpdate->m_bySrcSlot);
        if (!*ppItem)
            return 0x1811;
        return (*ppItem)->IsQuest_n_EventItem() == 1 ? 0x1843 : 1;
    }
    if (pUpdate->m_byOperation != 0x1B)
    {
        BSAssertFail();
        return 5;
    }
    if (pUpdate->m_bySlot >= pPetInventory->m_nSize)
        return 2;
    if (pPetInventory->GetItem(pUpdate->m_bySlot))
    {
        pUpdate->m_bySlot = pPetInventory->FindFirstEmptySlot(0);
        if (pUpdate->m_bySlot == SLOT_NONE)
            return 0x1807;
    }
    *ppItem = pInventory->GetItem(pUpdate->m_bySrcSlot);
    if (!*ppItem)
        return 0x1811;
    if ((*ppItem)->IsContainerSummonerItem() == 1 || (*ppItem)->IsQuest_n_EventItem() == 1
        || !(*ppItem)->CanTrade() || (*ppItem)->IsDevilSpirit() == 1)
        return 0x18B1;
    return 1;
}

// sub_524950 (player in ebx): an inventory item into the job slot 8. A job suit waits for its
// change (0x3041, 0x189B).
WORD CGObjPC::AttachJobEquipItem(STORAGE_UPDATE* pUpdate)
{
    BYTE bySrc = pUpdate->m_bySrcSlot;
    BYTE byDst = pUpdate->m_bySlot;
    if (bySrc == byDst)
        return 0x1806;
    int nSize = m_Inventory.m_nSize;
    if (bySrc >= nSize || byDst >= nSize)
        return 0x1806;
    CGStorage* pInventory = &m_Inventory;
    CGItem* pItem = pInventory->GetItem(bySrc);
    if (!pItem)
        return 0x1809;
    if (!pItem->GetRecord()->ID64)
        return 3;
    if (!pItem->IsJobEquip())
        return 0x180E;
    if (pInventory->GetItem(pUpdate->m_bySlot))
        return 0x1846;
    WORD wResult = pItem->CheckEquipSlot(this, pUpdate->m_bySlot);
    if (wResult != 1)
        return wResult;
    // The DWORD result is written as a WORD.
    DWORD dwResult = wResult;
    if (!pItem->CheckEquip((WORD*)&dwResult))
        return (WORD)dwResult;
    if (pItem->IsJobSuit() == 1)
        return SendJobSuitChange(this, pUpdate);
    pUpdate->m_byMoveType = 0;
    pInventory->MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
    return 1;
}

// sub_524B20 (update in ebx): the item of the job slot 8 into the first empty inventory slot.
WORD CGObjPC::DetachJobEquipItem(STORAGE_UPDATE* pUpdate)
{
    BYTE bySrc = pUpdate->m_bySrcSlot;
    BYTE byDst = pUpdate->m_bySlot;
    if (bySrc == byDst)
        return 0x1806;
    int nSize = m_Inventory.m_nSize;
    if (bySrc >= nSize || byDst >= nSize)
        return 0x1806;
    if (m_pLifeState[0x13])
        return 0x1847;
    CGStorage* pInventory = &m_Inventory;
    CGItem* pItem = pInventory->GetItem(bySrc);
    if (!pItem)
        return 0x1809;
    if (!pItem->IsJobEquip())
        return 0x180E;
    BYTE byFree = pInventory->FindFirstEmptySlot(13);
    if (byFree == SLOT_NONE)
        return 0x1807;
    DWORD dwResult = 1;
    if (!pItem->CheckUnequip((WORD*)&dwResult))
        return (WORD)dwResult;
    if (pItem->IsJobSuit() == 1)
        return SendJobSuitChange(this, pUpdate);
    pUpdate->m_bySlot = byFree;
    pUpdate->m_byMoveType = 0;
    pInventory->MoveItem(pUpdate->m_bySrcSlot, byFree);
    return 1;
}

// CGObjPC::AttachEquipItem (sub_524CD0, player in ecx, update in edi): an inventory item into an
// equipment slot (0 .. 12 but 8). Armour and accessories swap with what is there; a weapon, a
// shield or bullets may move the other hand's item out (a sub-update) and, for a bow or a
// crossbow, fetch the matching ammunition from the inventory.
WORD CGObjPC::AttachEquipItem(STORAGE_UPDATE* pUpdate)
{
    BYTE byState = m_pLifeState[6];
    if (byState == 2 || byState == 7)
        BSAssertFail();
    byState = m_pLifeState[6];
    if (byState == 2 || byState == 7)
    {
        LogAbuser("CGObjPC::AttachEquipItem", 1584, this);
        return 0x1811;
    }
    BYTE bySrc = pUpdate->m_bySrcSlot;
    BYTE byDst = pUpdate->m_bySlot;
    if (bySrc == byDst)
        return 0x1806;
    int nSize = m_Inventory.m_nSize;
    if (bySrc >= nSize || byDst >= nSize || bySrc < SLOT_FIRST_INVENTORY
        || (byDst >= SLOT_FIRST_INVENTORY && byDst < SLOT_END_INVENTORY))
        return 0x1806;

    CGStorage* pInventory = &m_Inventory;
    CGItem* pItem = pInventory->GetItem(bySrc);
    if (!pItem)
        return 0x1809;
    if (!pItem->HasID64())
        return 3;
    if (!pItem->IsEquip() && !pItem->IsBullet())
        return 0x180E;
    WORD wResult = pItem->CheckEquipSlot(this, pUpdate->m_bySlot);
    if (wResult != 1)
        return wResult;

    if (pItem->IsArmor() == 1)
    {
        // Armour must match the kind of the armour worn (slots 0 .. 5).
        int nWorn = pInventory->CountItem(0, 6, 1);
        BOOL bMove;
        if (!nWorn)
        {
            if (pInventory->GetItem(pUpdate->m_bySlot))
            {
                BSAssertFail();
                return 0x180A;
            }
            bMove = TRUE;
        }
        else
        {
            BYTE byWornSlot = SLOT_NONE;
            CGItem* pWorn = pInventory->GetFirstItem(6, &byWornSlot);
            if (!pWorn)
            {
                BSAssertFail();
                return 2;
            }
            if (pWorn->IsCompatibleWith(pItem) != 1)
            {
                if (nWorn == 1 && byWornSlot == pUpdate->m_bySlot)
                {
                    pUpdate->m_byMoveType = 3;
                    pInventory->SwapItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
                    return 1;
                }
                return 0x1832;
            }
            bMove = !pInventory->GetItem(pUpdate->m_bySlot);
        }
        if (bMove)
        {
            pUpdate->m_byMoveType = 0;
            pInventory->MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
        }
        else
        {
            pUpdate->m_byMoveType = 3;
            pInventory->SwapItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
        }
        return 1;
    }

    if (pItem->IsAccessory() == 1)
    {
        if (pInventory->GetItem(pUpdate->m_bySlot))
        {
            pUpdate->m_byMoveType = 3;
            pInventory->SwapItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
        }
        else
        {
            pUpdate->m_byMoveType = 0;
            pInventory->MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
        }
        return 1;
    }

    if (pItem->IsHandEquip() != 1)
        return 0x180E;

    {
        // bMoveWeapon: the weapon of slot 6 goes to byFree (a sub-update); bMoveShield: the item
        // of slot 7 goes out or the ammunition of byAmmoSlot comes in.
        int bMoveWeapon = 0;
        int bMoveShield = 0;
        CGItem* pWeapon = pInventory->GetItem(SLOT_WEAPON);
        CGItem* pShield = pInventory->GetItem(SLOT_SHIELD);
        BYTE byAmmoSlot = SLOT_NONE;
        int nAmmoKind;
        if (pItem->IsBow())
        {
            nAmmoKind = 1;
        }
        else
        {
            if (!pItem->IsCrossBow())
                goto FindFree;
            nAmmoKind = 2;
        }
        {
            WORD wAmmoTypeID;
            TypeID_Make(&wAmmoTypeID, 3, (WORD)nAmmoKind, 4, 0, 3);
            pInventory->FindItemHasSameTID(1, 13, m_Inventory.m_nCapacity,
                                        wAmmoTypeID, &byAmmoSlot);
        }
FindFree:
        BYTE byFree = pInventory->FindFirstEmptySlot(13);
        int bRoom = (!pWeapon || byFree != SLOT_NONE) ? 1 : 0;

        if (pItem->IsBullet() != 1 && pItem->IsShield() != 1)
        {
            // A weapon.
            if (!pShield)
                goto Equip;
            if (pItem->IsBow() || pItem->IsCrossBow())
            {
                if (pShield->IsShield() != 1)
                    goto Equip;
                if (bRoom == 1)
                {
                    bMoveShield = 1;
                    if (byFree == SLOT_NONE)
                        byFree = pUpdate->m_bySrcSlot;
                    goto Equip;
                }
                if (byAmmoSlot != SLOT_NONE)
                {
                    bMoveShield = 1;
                    goto Equip;
                }
            }
            else
            {
                const RefObjItem* pRef = (const RefObjItem*)pItem->GetRecord()->m_pRefObj;
                if (pRef->TwoHanded != 1)
                {
                    if (bRoom == 1)
                    {
                        if (pShield->IsBullet() == 1)
                        {
                            bMoveShield = 1;
                            goto Equip;
                        }
                        if (pShield->IsShield() != 1)
                            BSAssertFail();
                    }
                    else if (pShield->IsShield() != 1)
                    {
                        return 0x1807;
                    }
                    bMoveShield = 0;
                    goto Equip;
                }
                if (bRoom)
                {
                    if (byFree == SLOT_NONE)
                        byFree = pUpdate->m_bySrcSlot;
                    bMoveShield = 1;
                    goto Equip;
                }
            }
            return 0x1807;

Equip:
            if ((pItem->IsBow() || pItem->IsCrossBow()) && byAmmoSlot != SLOT_NONE && !pShield)
            {
                CGItem* pAmmo = pInventory->GetItem(byAmmoSlot);
                if (!pAmmo || !pAmmo->HasID64())
                    return 3;
            }
            if (pItem->IsWeaponType16())
            {
                // A siege weapon needs the siege authority of the reference (Params[4]).
                const RefObjItem* pRef = (const RefObjItem*)pItem->GetRecord()->m_pRefObj;
                if (!pRef)
                    return 0x18E0;
                CGuildCommon* pGuild = GObjPC_GetGuild(this);
                if (!pGuild)
                    return 0x18E0;
                GuildMember* pMember = pGuild->FindMember(GetCharID());
                if (!pMember)
                    return 0x18E0;
                if (!(pMember->GetSiegeAuthority() & *(const BYTE*)&pRef->Params[4].Param))
                    return 0x18E0;
            }
            if (pWeapon)
            {
                pUpdate->m_byMoveType = 3;
                pInventory->SwapItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
            }
            else
            {
                pUpdate->m_byMoveType = 0;
                pInventory->MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
            }
            STORAGE_UPDATE sub;
            if (bMoveShield == 1)
            {
                InitSubUpdate(&sub, pUpdate);
                sub.m_byOperation = 0;
                sub.m_bySrcSlot = SLOT_SHIELD;
                if ((pItem->IsBow() || pItem->IsCrossBow()) && byAmmoSlot != SLOT_NONE)
                {
                    sub.m_bySlot = byAmmoSlot;
                    sub.m_byMoveType = 3;
                    pInventory->SwapItem(sub.m_bySrcSlot, byAmmoSlot);
                }
                else
                {
                    sub.m_bySlot = byFree;
                    sub.m_byMoveType = 0;
                    pInventory->MoveItem(sub.m_bySrcSlot, byFree);
                }
                pUpdate->m_vecSub.push_back(sub);
            }
            else
            {
                if ((!pItem->IsBow() && !pItem->IsCrossBow()) || byAmmoSlot == SLOT_NONE
                    || pShield)
                    return 1;
                InitSubUpdate(&sub, pUpdate);
                sub.m_byOperation = 0;
                sub.m_byMoveType = 0;
                sub.m_bySrcSlot = byAmmoSlot;
                sub.m_bySlot = SLOT_SHIELD;
                pInventory->MoveItem(byAmmoSlot, SLOT_SHIELD);
                pUpdate->m_vecSub.push_back(sub);
            }
            return 1;
        }

        // A shield or bullets.
        CGItem* pOther;
        if (pItem->IsBullet() != 1)
        {
            // A shield: a two-handed weapon in slot 6 goes out.
            if (pWeapon && ((const RefObjItem*)pWeapon->GetRecord()->m_pRefObj)->TwoHanded == 1)
            {
                if (pWeapon->IsBow() || pWeapon->IsCrossBow())
                {
                    pOther = pShield;
                    if (pShield)
                    {
                        if (pShield->IsBullet() != 1)
                            BSAssertFail();
                        if (!bRoom)
                            return 0x1807;
                    }
                }
                else
                {
                    pOther = pShield;
                }
                bMoveWeapon = 1;
                if (byFree == SLOT_NONE)
                    byFree = pUpdate->m_bySrcSlot;
                goto PutOn;
            }
            pOther = pShield;
            goto PutOn;
        }
        if (pWeapon && ((pWeapon->IsBow() && pItem->IsArrow())
                        || (pWeapon->IsCrossBow() && pItem->IsBolt())))
        {
            if (byFree == SLOT_NONE)
                byFree = pUpdate->m_bySrcSlot;
            pOther = pShield;
            goto PutOn;
        }
        return 0x180E;

PutOn:
        if (!pOther)
        {
            pUpdate->m_byMoveType = 0;
            pInventory->MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
        }
        else
        {
            if (pOther->IsBullet() == 1 && pItem->IsBullet() == 1)
            {
                if (!pOther->GetRecord()->Data)
                {
                    // An empty stack of bullets is removed before the new one goes in.
                    pUpdate->m_byMoveType = 4;
                    pInventory->RemoveItemByUpdate(pUpdate, 1);
                    pInventory->MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
                    goto MoveWeapon;
                }
                if (!pItem->GetRecord()->Data)
                    BSAssertFail();
            }
            pUpdate->m_byMoveType = 3;
            pInventory->SwapItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
        }
MoveWeapon:
        if (bMoveWeapon != 1)
            return 1;
        if (byFree == SLOT_NONE)
            BSAssertFail();
        STORAGE_UPDATE sub;
        InitSubUpdate(&sub, pUpdate);
        sub.m_byOperation = 0;
        sub.m_byMoveType = 0;
        sub.m_bySrcSlot = SLOT_WEAPON;
        sub.m_bySlot = byFree;
        pInventory->MoveItem(SLOT_WEAPON, byFree);
        pUpdate->m_vecSub.push_back(sub);
        return 1;
    }
}

// CGObjPC::DetachEquipItem (sub_5255E0, player in ecx, update in edi): an equipped item into the
// first empty inventory slot. A bow or crossbow takes its ammunition of slot 7 along (a
// sub-update); a shield or bullets of slot 7 become the update itself.
WORD CGObjPC::DetachEquipItem(STORAGE_UPDATE* pUpdate)
{
    BYTE byState = m_pLifeState[6];
    if (byState == 2 || byState == 7)
        BSAssertFail();
    byState = m_pLifeState[6];
    if (byState == 2 || byState == 7)
    {
        LogAbuser("CGObjPC::DetachEquipItem", 2013, this);
        return 0x1811;
    }
    BYTE bySrc = pUpdate->m_bySrcSlot;
    BYTE byDst = pUpdate->m_bySlot;
    if (bySrc == byDst)
        return 0x1806;
    int nSize = m_Inventory.m_nSize;
    if (bySrc >= nSize || byDst >= nSize)
        return 0x1806;
    CGStorage* pInventory = &m_Inventory;
    CGItem* pItem = pInventory->GetItem(bySrc);
    if (!pItem)
        return 0x1809;
    if (!pItem->IsEquip() && !pItem->IsBullet())
        return 2;
    if (pInventory->FindFirstEmptySlot(13) == SLOT_NONE)
        return 0x1807;
    BOOL bHand = pItem->IsHandEquip() == 1;
    bySrc = pUpdate->m_bySrcSlot;
    if (!bHand)
    {
        if (bySrc != SLOT_WEAPON && bySrc != SLOT_SHIELD && bySrc != SLOT_JOB)
        {
            pUpdate->m_byMoveType = 0;
            pUpdate->m_bySlot = pInventory->FindFirstEmptySlot(13);
            pInventory->MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
            return 1;
        }
        return 0x1806;
    }
    if (bySrc != SLOT_WEAPON && bySrc != SLOT_SHIELD)
        return 0x1806;

    int bMoveItem = 0;
    int bMoveShield = 0;
    if (pItem->IsBow() || pItem->IsCrossBow())
    {
        if (pInventory->GetItem(SLOT_SHIELD))
        {
            if (pInventory->CountEmptySlot(13, -1) < 2)
                return 0x1807;
            bMoveItem = 1;
            bMoveShield = 1;
        }
        else
        {
            bMoveItem = 1;
        }
    }
    else if (pItem->IsBullet() || pItem->IsShield())
    {
        bMoveShield = 1;
    }
    else
    {
        bMoveItem = 1;
    }

    BYTE byFree = SLOT_NONE;
    if (bMoveItem == 1)
    {
        byFree = pInventory->FindFirstEmptySlot(13);
        if (byFree == SLOT_NONE)
            BSAssertFail();
        pUpdate->m_byMoveType = 0;
        pUpdate->m_bySrcSlot = SLOT_WEAPON;
        pUpdate->m_bySlot = byFree;
        if (!pInventory->GetItem(SLOT_WEAPON) || pInventory->GetItem(pUpdate->m_bySlot))
            BSAssertFail();
        pInventory->MoveItem(pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
    }
    else
    {
        pUpdate->m_byOperation = 0xFF;
        pUpdate->m_byMoveType = 6;
        pUpdate->m_bySlot = SLOT_NONE;
        pUpdate->m_bySrcSlot = SLOT_NONE;
    }
    if (bMoveShield == 1)
    {
        STORAGE_UPDATE sub;
        InitSubUpdate(&sub, pUpdate);
        sub.m_byOperation = 0;
        sub.m_byMoveType = 0;
        sub.m_bySrcSlot = SLOT_SHIELD;
        sub.m_bySlot = pInventory->FindFirstEmptySlot(byFree == SLOT_NONE ? 13 : byFree + 1);
        if (!pInventory->GetItem(sub.m_bySrcSlot) || pInventory->GetItem(sub.m_bySlot))
            BSAssertFail();
        pInventory->MoveItem(sub.m_bySrcSlot, sub.m_bySlot);
        if (bMoveItem == 1)
            pUpdate->m_vecSub.push_back(sub);
        else
            *pUpdate = sub;
    }
    return 1;
}

// sub_525950 (player in eax): operation 0x24, an inventory item into the avatar inventory. No
// second avatar item of the same TypeID; an attachment needs a dress with children.
WORD CGObjPC::AttachAvatarItem(STORAGE_UPDATE* pUpdate)
{
    BYTE bySrc = pUpdate->m_bySrcSlot;
    if (bySrc < SLOT_FIRST_INVENTORY || bySrc >= SLOT_END_INVENTORY)
        return 3;
    CGStorage* pInventory = &m_Inventory;
    CGItem* pItem = pInventory->GetItem(bySrc);
    if (!pItem)
        return 0x1809;
    if (!pItem->GetRecord()->ID64)
        return 3;
    WORD wResult = pItem->CheckEquipSlot(this, pUpdate->m_bySlot);
    if (wResult != 1)
        return wResult;
    if (pItem->IsAvatarItem() || pItem->IsDevilSpirit())
    {
        // The TypeID is passed as a DWORD whose high WORD is not set.
        WORD wTypeID;
        pItem->GetTID(&wTypeID);
        BYTE bySlot = SLOT_NONE;
        if (!m_AvatarInventory.FindItemHasSameTID(1, 0, 5, wTypeID, &bySlot))
        {
            // An attachment (3-3-2 of the avatar kinds) needs a dress (3-1-13-2) with children.
            BOOL bAllowed = TRUE;
            if (pItem->IsAvatarType3_2() == 1)
            {
                bAllowed = FALSE;
                TypeID_Make(&wTypeID, 3, 2, 13, 0, 1);
                CGItem* pDress = m_AvatarInventory.FindItemHasSameTID(1, 0, 5,
                                                             wTypeID, &bySlot);
                if (pDress)
                {
                    BYTE byChildren = ((const RefObjItem*)pDress->GetRecord()->m_pRefObj)
                                          ->ChildItemCount;
                    if (byChildren)
                    {
                        if (byChildren != 1)
                            BSAssertFail();
                        bAllowed = TRUE;
                    }
                }
            }
            if (bAllowed)
            {
                if (pItem->IsAvatarPeriodValid())
                    return pInventory->MoveItemTo(pUpdate, &m_AvatarInventory);
                return 0x18F9;
            }
        }
    }
    return 0x180E;
}

// CGObjPC::DetachAvatarAttachment (sub_525C50, __thiscall): the attachment (TypeID 3-1-13-3) of
// the avatar inventory goes to an empty inventory slot other than the update's (a sub-update
// of operation 0x23 appended first). 0x1809 without an attachment.
WORD CGObjPC::DetachAvatarAttachment(STORAGE_UPDATE* pUpdate)
{
    BYTE byAttachSlot = SLOT_NONE;
    CGStorage* pAvatarInventory = &m_AvatarInventory;
    // The TypeID is passed as a DWORD whose high WORD is not set.
    if (!pAvatarInventory->FindItemHasSameTID(1, 0, m_AvatarInventory.m_nSize,
                                     TYPEID_AVATAR_ATTACHMENT, &byAttachSlot))
        return 0x1809;
    int nFirst = 13;
    BYTE byFree = SLOT_NONE;
    if ((unsigned int)m_Inventory.m_nSize > 13)
    {
        for (;;)
        {
            byFree = m_Inventory.FindFirstEmptySlot(nFirst);
            if (byFree == SLOT_NONE)
                return 0x1807;
            if (byFree != pUpdate->m_bySlot)
                break;
            // The update's own slot is taken only when it is the last one.
            nFirst = byFree + 1;
            if ((unsigned int)nFirst >= (unsigned int)m_Inventory.m_nSize)
                break;
        }
    }
    STORAGE_UPDATE sub;
    InitSubUpdate(&sub, pUpdate);
    sub.m_bySrcSlot = byAttachSlot;
    sub.m_byOperation = 0x23;
    sub.m_byMoveType = 0;
    sub.m_bySlot = byFree;
    pUpdate->m_vecSub.push_back(sub);
    // The local copy is moved; a slot change of the move does not reach the appended copy.
    WORD wResult = pAvatarInventory->MoveItemTo(&sub, &m_Inventory);
    return wResult;
}

// sub_525AC0 (player in edi): operation 0x23, an avatar item into the first empty inventory
// slot. A dress takes its attachment along (CGObjPC::DetachAvatarAttachment).
WORD CGObjPC::DetachAvatarItem(STORAGE_UPDATE* pUpdate)
{
    CGStorage* pAvatarInventory = &m_AvatarInventory;
    CGItem* pItem = pAvatarInventory->GetItem(pUpdate->m_bySrcSlot);
    if (!pItem)
        return 0x1809;
    if (!pItem->GetRecord()->ID64)
        return 3;
    if (!pItem->IsAvatarItem() && !pItem->IsDevilSpirit())
        return 0x180E;
    BYTE byFree = m_Inventory.FindFirstEmptySlot(13);
    if (byFree == SLOT_NONE)
        return 0x1807;
    pUpdate->m_bySlot = byFree;
    if (byFree < SLOT_FIRST_INVENTORY)
    {
        LogPrintf(0x2000000,
                  "Ooops! Trying to move Avatar Inventory to PC equip chest! [char: %s, from: "
                  "AvatarInventory(%d), to: PC Inventory(%d)]",
                  GetCharName(), pUpdate->m_bySrcSlot, byFree);
        return 2;
    }
    if (pItem->IsAvatarType2() != 1)
        return pAvatarInventory->MoveItemTo(pUpdate, &m_Inventory);
    BYTE byAttachSlot = SLOT_NONE;
    WORD wTypeID;
    TypeID_Make(&wTypeID, 3, 3, 13, 0, 1);
    BOOL bNoAttachment = pAvatarInventory->FindItemHasSameTID(1, 0,
                                                     m_AvatarInventory.m_nSize, wTypeID,
                                                     &byAttachSlot) == NULL;
    if (bNoAttachment)
    {
        if (m_Inventory.CountEmptySlot(13, -1) < 1)
            return 0x1807;
    }
    else if (m_Inventory.CountEmptySlot(13, -1) < 2)
    {
        return 0x1807;
    }
    WORD wResult = DetachAvatarAttachment(pUpdate);
    if (wResult == 0x1809 || wResult == 1)
        return pAvatarInventory->MoveItemTo(pUpdate, &m_Inventory);
    return wResult;
}

// sub_525DC0 (item in eax; player, update pushed): who takes the picked item. A specialty goes
// into the cart of the player (operation 0x11); anything else goes to the player or, in a
// party that shares the items, to the next member (CParty::RotateMembers) who is alive, in the
// same world and within 1000 units (operation 6). An expendable 3-3-9 other than
// ITEM_QNO_RM_ARCHEMY is never shared.
WORD CGObjPC::SelectPickReceiver(CGItem* pItem, STORAGE_UPDATE* pUpdate)
{
    if (pItem->IsSpecialty())
    {
        switch ((BYTE)GetJobState())
        {
        case 1:
            if (pItem->IsCreatedBy(this) != 1)
                return 0x1863;
            break;
        case 2:
            if (pItem->IsCreatedBy(this) == 1)
                return 0x186F;
            break;
        case 3:
            return 0x1863;
        default:
            return 0x1864;
        }
        if (!IHaveCart())
            return 0x1861;
        // BUG(GS-873): the range to the cart is the length of a zero vector: never 1000 or more.
        Vector3 vOffset = { 0.0f, 0.0f, 0.0f };
        if (!(vOffset.Length() < 1000.0))
            return 4;
        if (!IsPC())
            BSAssertFail();
        pUpdate->m_byOperation = 0x11;
        pUpdate->m_pPC2 = (CGObjPC*)m_COSManager.GetCart();
        pUpdate->m_dw30 = m_COSManager.GetCart()->m_dwGameID;
        pUpdate->m_pPC = this;
        return 1;
    }

    CGObjPC* pReceiver = NULL;
    WORD wTypeID;
    WORD wTID = *pItem->GetTID(&wTypeID);
    if (InstanceItem_IsTypeID(wTID, 3, 9)
        && CompareStringA(0x400, 0, pItem->GetCodeName(), 19, "ITEM_QNO_RM_ARCHEMY", 19) != 2)
        goto Done;
    {
        CParty* pParty = m_pParty;
        if (!pParty || !(pParty->m_byType & 2) || (int)pParty->m_listMember.size() <= 0)
            goto Done;
        for (int i = 0; i < (int)m_pParty->m_listMember.size(); ++i)
        {
            DWORD dwJID = CParty::RotateMembers((BYTE*)m_pParty);
            if (!dwJID)
                break;
            // BUG(GS-874): a member found dead or in another world stays the receiver when the
            // loop ends with him (only a member out of range is dropped).
            pReceiver = CGame::FindPCByJID(dwJID);
            if (!pReceiver || pReceiver->GetLifeState() != 1)
                continue;
            GOBJ_POSITION posMember;
            GOBJ_POSITION posPC;
            GOBJ_POSITION* pMemberWorld = pReceiver->GetWorldID(&posMember);
            if (*(DWORD*)pMemberWorld != *(DWORD*)GetWorldID(&posPC))
                continue;
            const GOBJ_PLACE& placeMember = pReceiver->GetPlace();
            const GOBJ_PLACE& placePC = GetPlace();
            Vector3 vTo = { placeMember.x, placeMember.y, placeMember.z };
            Vector3 vFrom = { placePC.x, placePC.y, placePC.z };
            WORD wMemberRegion;
            WORD wPCRegion;
            const WORD* pMemberRegion = pReceiver->GetRegionID(&wMemberRegion);
            const WORD* pPCRegion = GetRegionID(&wPCRegion);
            Vector3 vOffset;
            RegionID::GetOffset(&vOffset, &vTo, &vFrom, pPCRegion, pMemberRegion);
            if (vOffset.Length() <= 1000.0)
                break;
            pReceiver = NULL;
        }
    }
    if (!pReceiver)
    {
Done:
        pReceiver = this;
    }
    pUpdate->m_pPC2 = pReceiver;
    pUpdate->m_byOperation = 6;
    pUpdate->m_pPC = pReceiver;
    pUpdate->m_dw30 = pReceiver->m_dwGameID;
    return 1;
}

// ---------------------------------------------------------------------------------------------
// The handlers

// Operation 0 moves inside the inventory and to / from the equipment, operation 0x10 inside
// the inventory of the pet of the update's ID.
WORD CGObjPC::StorageOp_MoveItem(STORAGE_UPDATE* pUpdate)
{
    if (pUpdate->m_byOperation)
    {
        if (pUpdate->m_byOperation != 0x10)
        {
            BSAssertFail();
            return 5;
        }
        CGObjCOS* pCOS = m_COSManager.FindCOS(pUpdate->m_dw30);
        if (!pCOS)
            return 5;
        pUpdate->m_pPC2 = (CGObjPC*)pCOS;
        return pCOS->m_Inventory.MoveItemInside(pUpdate);
    }
    BYTE bySrc = pUpdate->m_bySrcSlot;
    if (bySrc < SLOT_FIRST_INVENTORY)
    {
        BYTE byDst = pUpdate->m_bySlot;
        if (byDst < SLOT_FIRST_INVENTORY || byDst >= SLOT_END_INVENTORY)
            return 5;
        if (bySrc == SLOT_JOB)
            return DetachJobEquipItem(pUpdate);
        return DetachEquipItem(pUpdate);
    }
    if (bySrc >= SLOT_END_INVENTORY || pUpdate->m_bySlot < SLOT_FIRST_INVENTORY
        || pUpdate->m_bySlot >= SLOT_END_INVENTORY)
    {
        if (bySrc >= SLOT_END_INVENTORY)
            return 5;
        BYTE byDst = pUpdate->m_bySlot;
        if (byDst >= SLOT_FIRST_INVENTORY)
            return 5;
        if (byDst == SLOT_JOB)
            return AttachJobEquipItem(pUpdate);
        return AttachEquipItem(pUpdate);
    }
    return m_Inventory.MoveItemInside(pUpdate);
}

// Operations 0x1A (from the silk pet of the update's ID) and 0x1B (to it): the move is an item
// exchange job (AQ_ItemXChanger, trade kind 4 / 3).
WORD CGObjPC::StorageOp_MoveAlliedStorage(STORAGE_UPDATE* pUpdate)
{
    BYTE byOperation = pUpdate->m_byOperation;
    if (byOperation != 0x1B && byOperation != 0x1A && byOperation != 0x31 && byOperation != 0x32)
        BSAssertFail();
    CGObjCOS* pPet = m_COSManager.FindCOS(pUpdate->m_dw0C);
    if (!pPet || !pPet->IsSilkPet())
        return 3;

    CGStorage* pTo;
    CGStorage* pFrom;
    switch (pUpdate->m_byOperation)
    {
    case 0x1A:
        pTo = &m_Inventory;
        pFrom = &pPet->m_Inventory;
        break;
    case 0x1B:
        pTo = &pPet->m_Inventory;
        pFrom = &m_Inventory;
        break;
    default:
        BSAssertFail();
        return 5;
    }
    if (!pTo || !pFrom)
        return 2;

    TRADE_INFO trade;
    trade.dwContextID = m_dwGameID;
    trade.dwStep = 5;
    trade.dwSlotIndex = 0xFFFFFFFF;
    CGItem* pItem = NULL;
    WORD wResult = CGObjPC::CheckAlliedStorageMove(&pItem, pUpdate, &m_Inventory,
                                                 &pPet->m_Inventory);
    if (wResult != 1)
        return wResult;

    trade.nContext = (pUpdate->m_byOperation == 0x1A) + TRADE_CONTEXT_PC_3;
    switch (pUpdate->m_byOperation)
    {
    case 0x1A:
        trade.aSide[0].dwID = pUpdate->m_dw0C;
        trade.aSide[0].strName = pPet->GetCharName();
        trade.aSide[0].dwCharID = (DWORD)pPet->GetID64();
        trade.aSide[0].nGold = 0;
        trade.aSide[1].dwID = m_dwGameID;
        trade.aSide[1].strName = GetCharName();
        trade.aSide[1].dwCharID = (DWORD)GetID64();
        trade.aSide[1].nGold = 0;
        break;
    case 0x1B:
        trade.aSide[0].dwID = m_dwGameID;
        trade.aSide[0].strName = GetCharName();
        trade.aSide[0].dwCharID = (DWORD)GetID64();
        trade.aSide[0].nGold = 0;
        trade.aSide[1].dwID = pUpdate->m_dw0C;
        trade.aSide[1].strName = pPet->GetCharName();
        trade.aSide[1].dwCharID = (DWORD)pPet->GetID64();
        trade.aSide[1].nGold = 0;
        break;
    default:
        BSAssertFail();
        return 5;
    }

    trade_item* pTradeItem = new trade_item;
    pTradeItem->m_bySlot = pUpdate->m_bySrcSlot;
    pTradeItem->m_nDBID = pItem->GetID64();
    pTradeItem->m_byDestSlot = pUpdate->m_bySlot;
    BYTE byIndex;
    trade.AddItem(pItem->m_pOwner->m_dwGameID, pTradeItem, &byIndex);
    pTo->SetItem(pUpdate->m_bySlot, pFrom->PopItem(pUpdate->m_bySrcSlot));

    BOOL bPosted = FALSE;
    AQ_ItemXChanger* pJob = AQ_ItemXChanger::Alloc();
    if (pJob->Init(pUpdate, &trade))
    {
        if (GameDBJob_Post(pJob, 1) == 1)
            bPosted = TRUE;
    }
    else
    {
        pJob->ReturnToPool();
    }
    trade.Reset();
    if (bPosted)
        return 1;
    LogPrintf(0x2000001,
              "MoveAlliedStorageOperation Failed!! CharName[%s] SP operation[%d] from[%d]to[%d]",
              GetCharName(), pUpdate->m_byOperation, pUpdate->m_bySrcSlot, pUpdate->m_bySlot);
    return 0x1811;
}

// Operation 1: a move inside the chest.
WORD CGObjPC::StorageOp_ChestMoveItem(STORAGE_UPDATE* pUpdate)
{
    WORD wResult = CheckStorageNPC(this, pUpdate, INTERACTION_CHEST);
    if (wResult != 1)
        return wResult;
    wResult = m_Chest.MoveItemInside(pUpdate);
    if (wResult == 1)
        pUpdate->m_adwParam[0] = 0;
    return wResult;
}

// Operation 3: a chest item into the inventory.
WORD CGObjPC::StorageOp_ChestToInventory(STORAGE_UPDATE* pUpdate)
{
    if (!m_Chest.m_pOwner || m_Chest.m_nType == -1)
        return 3;
    if (pUpdate->m_bySlot < SLOT_FIRST_INVENTORY)
        return 5;
    WORD wResult = CheckStorageNPC(this, pUpdate, INTERACTION_CHEST);
    if (wResult != 1)
        return wResult;
    return m_Chest.MoveItemTo(pUpdate, &m_Inventory);
}

// Operation 2: an inventory item into the chest for the keeping fee of the stack (1 ..
// 10,000,000 gold, reason 0x21).
WORD CGObjPC::StorageOp_InventoryToChest(STORAGE_UPDATE* pUpdate)
{
    if (!m_Chest.m_pOwner || m_Chest.m_nType == -1)
        return 3;
    if (pUpdate->m_bySrcSlot < SLOT_FIRST_INVENTORY)
        return 5;
    WORD wResult = CheckStorageNPC(this, pUpdate, INTERACTION_CHEST);
    if (wResult != 1)
        return wResult;
    CGItem* pItem = m_Inventory.GetItem(pUpdate->m_bySrcSlot);
    if (!pItem)
        return 0x1809;
    if (!pItem->CanBorrowFlag80())
        return 0x1843;
    pUpdate->m_wCount = (WORD)pItem->GetStockCount();
    if ((short)pUpdate->m_wCount <= 0)
        BSAssertFail();
    // The product is taken as an unsigned DWORD.
    StorageUpdate_SetGold(pUpdate,
                          (DWORD)((short)pUpdate->m_wCount * pItem->GetKeepingFee()));
    StorageUpdate_ClampFee(pUpdate);
    if (pUpdate->m_List.anValue[0] > GetRecord()->RemainGold)
        return 0x180F;
    wResult = m_Inventory.MoveItemTo(pUpdate, &m_Chest);
    if (wResult == 1)
        OffsetGold(-pUpdate->m_List.anValue[0], 0x21, 1, 0);
    return wResult;
}

// Operations 0x20 (gold into the guild chest, reason 29) and 0x21 (out of it, reason 39) while
// the guild chest is open (state byte 6 of 6).
WORD CGObjPC::StorageOp_GuildChestGold(STORAGE_UPDATE* pUpdate)
{
    if (!m_GuildChest.m_pOwner || m_GuildChest.m_nType == -1)
        return 3;
    if (m_pLifeState[6] != 6)
        return 0x1834;
    __int64 nAmount = pUpdate->m_List.anValue[0];
    if (nAmount <= 0)
        return 0x1829;
    BOOL bDeposit = pUpdate->m_byOperation == 0x20;
    __int64 nLimit = bDeposit ? GetRecord()->RemainGold : m_nGuildChestGold;
    if (nAmount > nLimit)
        return 0x180F;
    m_nGuildChestGold += bDeposit ? nAmount : -nAmount;
    nAmount = pUpdate->m_List.anValue[0];
    OffsetGold(pUpdate->m_byOperation == 0x20 ? -nAmount : nAmount,
               pUpdate->m_byOperation != 0x20 ? 39 : 29, 1, 0);
    if (m_nGuildChestGold < 0)
        BSAssertFail();
    if (GetRecord()->RemainGold < 0)
        BSAssertFail();
    pUpdate->m_bySlot = SLOT_NONE;
    pUpdate->m_bySrcSlot = SLOT_NONE;
    return 1;
}

// Operation 0x1E: an inventory item into the guild chest for half the keeping fee of the stack
// (1 .. 10,000,000 gold, reason 29).
WORD CGObjPC::StorageOp_InventoryToGuildChest(STORAGE_UPDATE* pUpdate)
{
    if (!m_GuildChest.m_pOwner || m_GuildChest.m_nType == -1)
        return 3;
    if (pUpdate->m_bySrcSlot < SLOT_FIRST_INVENTORY)
        return 5;
    WORD wResult = CheckStorageNPC(this, pUpdate, INTERACTION_GUILD_CHEST);
    if (wResult != 1)
        return wResult;
    CGItem* pItem = m_Inventory.GetItem(pUpdate->m_bySrcSlot);
    if (!pItem)
        return 0x1809;
    if (!pItem->CanBorrowFlag40() || pItem->IsQuest_n_EventItem() || !pItem->CanTrade())
        return 0x1843;
    pUpdate->m_wCount = (WORD)pItem->GetStockCount();
    if ((short)pUpdate->m_wCount <= 0)
        BSAssertFail();
    __int64 nFee = (__int64)((double)(DWORD)(pItem->GetKeepingFee()
                                             * (short)pUpdate->m_wCount) * 0.5);
    StorageUpdate_SetGold(pUpdate, nFee);
    StorageUpdate_ClampFee(pUpdate);
    if (pUpdate->m_List.anValue[0] > GetRecord()->RemainGold)
        return 0x180F;
    wResult = m_Inventory.MoveItemTo(pUpdate, &m_GuildChest);
    if (wResult == 1)
        OffsetGold(-pUpdate->m_List.anValue[0], 29, 1, 0);
    return wResult;
}

// Operation 0x1F: a guild chest item into the inventory.
WORD CGObjPC::StorageOp_GuildChestToInventory(STORAGE_UPDATE* pUpdate)
{
    if (!m_GuildChest.m_pOwner || m_GuildChest.m_nType == -1)
        return 3;
    if (pUpdate->m_bySlot < SLOT_FIRST_INVENTORY)
        return 5;
    WORD wResult = CheckStorageNPC(this, pUpdate, INTERACTION_GUILD_CHEST);
    if (wResult != 1)
        return wResult;
    return m_GuildChest.MoveItemTo(pUpdate, &m_Inventory);
}

// Operation 0x1D: a move inside the guild chest.
WORD CGObjPC::StorageOp_GuildChestMoveItem(STORAGE_UPDATE* pUpdate)
{
    WORD wResult = CheckStorageNPC(this, pUpdate, INTERACTION_GUILD_CHEST);
    if (wResult != 1)
        return wResult;
    wResult = m_GuildChest.MoveItemInside(pUpdate);
    if (wResult == 1)
        pUpdate->m_adwParam[0] = 0;
    return wResult;
}

// Operations 6 and 0x11: the item on the ground of the update's ID is picked up (into the
// inventory of the receiver CGObjPC::SelectPickReceiver chooses); the player turns to it (0x3036).
WORD CGObjPC::StorageOp_PickItem(STORAGE_UPDATE* pUpdate)
{
    if (QB_IsBlocked(1))
        return 0x185F;
    CGObj* pObj = NULL;
    // The DWORD result is written as a WORD.
    DWORD dwResult = 2;
    CanPickItem(pUpdate->m_dw0C, (WORD*)&dwResult, 10.0f, &pObj);
    if ((WORD)dwResult != 1)
        return (WORD)dwResult;
    if (!pObj || !pObj->IsItem())
        return 3;
    CGItem* pItem = (CGItem*)pObj;
    if (!pItem->CanPick())
        return 0x1839;
    if (pItem->m_dwPickOwnerJID == 0xFFFFFFFF)
        return 3;
    WORD wResult = SelectPickReceiver(pItem, pUpdate);
    if (wResult != 1)
        return wResult;

    CGObjPC* pTaker = pUpdate->m_pPC;
    CGObjPC* pReceiver = pUpdate->m_pPC2;
    if (!pTaker || !pReceiver || !pTaker->IsPC() || pTaker->m_pLifeState[4] == 1)
        return 2;
    if (pItem->IsSpecialty())
    {
        if (pTaker->GetJobState() == 2 && pTaker->GetTeleportState())
            return 0x186E;
        if (pItem->IsSpecialtyType2())
        {
            m_Trijob.SetSafeTradeStatus(0);
            SendTrijobState(0x40);
        }
    }
    int nMaxContain = pItem->GetMaxContain();
    if (nMaxContain != -1)
    {
        int nCount = pItem->IsEquip() ? 1 : pItem->GetStockCount();
        int nHave = m_Inventory.CountItemsHasSameRefObj(1, 13, m_Inventory.m_nSize,
                                                     pItem->GetRecord()->m_pRefObj);
        if ((unsigned int)(nCount + nHave) > (unsigned int)nMaxContain)
            return 0x1872;
    }

    GOBJ_PLACE placeItem = pItem->GetPlace();
    pUpdate->m_adwParam[1] = pItem->GetRefObjID();
    WORD wTypeID;
    pUpdate->m_adwParam[2] = *pItem->GetTID(&wTypeID);
    pUpdate->m_adwParam[3] = pItem->GetRecord()->Data;
    BOOL bGold = pItem->IsGold();
    BOOL bSpecialty = pItem->IsSpecialty();
    BYTE byTraderState = Sub5237A0(bSpecialty);
    pItem->GetStockCount();
    if (pItem->GetID64())
    {
        // An item on the ground with a database ID: logged, then the ID is dropped.
        BSAssertFail();
        const char* pszCreater = pItem->GetCreaterName();
        int nStock = pItem->GetStockCount();
        LogPrintf(0x2000000, "ItemName: %s, stock_count: %d, CreaterName: %s",
                  pItem->GetCodeName(), nStock, pszCreater);
        pItem->SetID64(0);
    }
    wResult = pReceiver->PickItemIntoInventory(pItem, pUpdate);
    if (wResult != 1)
    {
        // A party member who has no room is told; the picker gets 0x18DA.
        if (this == pReceiver || wResult != 0x1807)
            return wResult;
        CParty* pParty = m_pParty;
        if (!pParty || !(pParty->m_byType & 2))
            return wResult;
        CGObjPC* pTell;
        if (pReceiver->IsCOS())
            pTell = (CGObjPC*)((CGObjCOS*)pReceiver)->m_pOwner;
        else if (pReceiver->IsPC())
            pTell = pReceiver;
        else
            return 0x18DA;
        if (pTell)
            pTell->SendError(0xB034, 0x1807);
        return 0x18DA;
    }

    UpdateTraderState(bSpecialty, byTraderState);
    if (!bGold && m_pParty)
        m_pParty->NotifyPickedItem(pUpdate);
    const GOBJ_PLACE& placePC = GetPlace();
    Vector3 vFrom = { placePC.x, placePC.y, placePC.z };
    WORD wRegion;
    const WORD* pRegion = GetRegionID(&wRegion);
    Vector3 vOffset;
    RegionID::GetOffset(&vOffset, &placeItem.pos, &vFrom, pRegion, &placeItem.wRegionID);
    float fDegree = (float)(GameMath_Atan2(vOffset.z, vOffset.x) * 57.29578018188477);
    BYTE byAngle = (BYTE)(int)(fDegree / 360.0 * 255.0);
    CMsg* pMsg = GameMsg_Alloc(0x3036);
    pMsg->WriteBytes(&m_dwGameID, 4);
    pMsg->WriteBytes(&byAngle, 1);
    SendToRegion(this, pMsg);
    return 1;
}

// Operations 7 (an inventory item to the ground), 0x17 (the same forced by the server, not on a
// teenage shard and not for the weapon) and 0x12 (a cart item to the ground).
WORD CGObjPC::StorageOp_DropItem(STORAGE_UPDATE* pUpdate)
{
    if (NotifyIfBlocked(1) == 1)
        return 2;
    if (QB_IsBlocked(2))
        return 0x185F;
    if (m_pLifeState[6])
        return 2;
    pUpdate->m_adwParam[1] = 0;
    pUpdate->m_adwParam[2] = 0;
    if (pUpdate->m_byOperation == 7)
    {
        if (pUpdate->m_bySrcSlot < SLOT_FIRST_INVENTORY)
            return 0x186D;
        return DropInventoryItem(pUpdate);
    }
    if (pUpdate->m_byOperation == 0x17)
    {
        if (GetSingleton_CMainProcess()->GetShardInfo().bTeenage)
            return 2;
        if (pUpdate->m_bySrcSlot == SLOT_WEAPON)
        {
            LogPrintf(0x2000001, "Can't drop equipped weapon forcely by server !!!");
            return 0x1806;
        }
        pUpdate->m_byOperation = 7;
        return DropInventoryItem(pUpdate);
    }
    CGObjCOS* pCart = m_COSManager.GetCart();
    if (!pCart)
        return 5;
    pUpdate->m_pPC2 = (CGObjPC*)pCart;
    pUpdate->m_dw30 = pCart->m_dwGameID;
    BYTE byTraderState = Sub5237A0(1);
    // The cart drops its item through the player's drop code.
    WORD wResult = ((CGObjPC*)pCart)->DropInventoryItem(pUpdate);
    if (wResult == 1)
        UpdateTraderState(1, byTraderState);
    return wResult;
}

// Operation 0x18: a purchase from the silk mall (shop group +12, index +14) into the inventory.
WORD CGObjPC::StorageOp_BuySilkmallItem(STORAGE_UPDATE* pUpdate)
{
    if (!g_pShopFactory)
        BSAssertFail();
    CShopApp* pShopApp = g_pShopFactory->FindShopApp(pUpdate->m_w12, pUpdate->m_by14);
    if (!pShopApp)
    {
        LogPrintf(0x2000000,
                  "SilkShop was not registered. You can't buy any cash item. shopGroup_id(%d), "
                  "shopIndex_InGroup(%d)",
                  pUpdate->m_w12, pUpdate->m_by14);
        return 2;
    }
    CGShop* pShop = static_cast<CGShop*>(pShopApp);
    WORD wResult = pShop->CheckAccess(this);
    if (wResult == 1)
        return pShop->BuyItem(this, &m_Inventory, 13, pUpdate);
    return wResult;
}

// Operations 8 / 0x2B (into the inventory) and 0x13 (into the cart): a purchase from the shop
// of the NPC the player talks to, while the server runs (state 5).
WORD CGObjPC::StorageOp_BuyItem(STORAGE_UPDATE* pUpdate)
{
    if (QB_IsBlocked(4))
        return 0x185F;
    if (g_pSelfBody->nState != 5)
        return 2;
    int nFirst = 0;
    if ((short)pUpdate->m_wCount <= 0)
        return 0x1829;
    CGObjChar* pNPC = NULL;
    WORD wResult = FindInteractionNPC(&pNPC, pUpdate->m_dw0C);
    if (wResult != 1)
        return wResult;
    if (!pNPC->HasInteraction(1))
        return 3;
    CGObjNPCNPC* pShopNPC = (CGObjNPCNPC*)pNPC;
    if (!pShopNPC->m_pShop)
        BSAssertFail();
    CGStorage* pStorage;
    BYTE byOperation = pUpdate->m_byOperation;
    if (byOperation == 8 || byOperation == 0x2B)
    {
        nFirst = 13;
        pStorage = &m_Inventory;
    }
    else
    {
        if (byOperation != 0x13)
            BSAssertFail();
        CGObjCOS* pCart = m_COSManager.GetCart();
        if (!pCart)
            return 5;
        pUpdate->m_pPC2 = (CGObjPC*)pCart;
        pUpdate->m_dw30 = pCart->m_dwGameID;
        pStorage = &pCart->m_Inventory;
    }
    if (!pStorage)
        return 5;
    CShopApp* pShopApp = pShopNPC->m_pShop->GetShopApp(pUpdate->m_by14);
    if (!pShopApp)
        return 5;
    CGShop* pShop = static_cast<CGShop*>(pShopApp);
    wResult = pShop->CheckAccess(this);
    if (wResult == 1)
        return pShop->BuyItem(this, pStorage, nFirst, pUpdate);
    return wResult;
}

// Operations 9 (from the inventory) and 0x14 (from the cart): a sale to the shop of the NPC the
// player talks to.
WORD CGObjPC::StorageOp_SellItem(STORAGE_UPDATE* pUpdate)
{
    if (QB_IsBlocked(16))
        return 0x185F;
    if ((short)pUpdate->m_wCount <= 0)
        return 0x1829;
    CGStorage* pStorage;
    if (pUpdate->m_byOperation == 9)
    {
        if (pUpdate->m_bySrcSlot < SLOT_FIRST_INVENTORY)
            return 0x183F;
        pStorage = &m_Inventory;
    }
    else
    {
        if (pUpdate->m_byOperation != 0x14)
            BSAssertFail();
        CGObjCOS* pCart = m_COSManager.GetCart();
        if (!pCart)
            return 5;
        pStorage = &pCart->m_Inventory;
        pUpdate->m_pPC2 = (CGObjPC*)pCart;
        pUpdate->m_dw30 = pCart->m_dwGameID;
    }
    if (!pStorage)
        return 5;
    if (pUpdate->m_bySrcSlot >= pStorage->m_nSize)
        return 0x1806;
    CGObjChar* pNPC = NULL;
    WORD wResult = FindInteractionNPC(&pNPC, pUpdate->m_dw0C);
    if (wResult != 1)
        return wResult;
    if (!pNPC->HasInteraction(1))
        return 3;
    CShopApp* pShopApp = ((CGObjNPCNPC*)pNPC)->m_pShop->GetShopApp(pUpdate->m_by14);
    if (!pShopApp)
        return 5;
    return static_cast<CGShop*>(pShopApp)->SellItem(pStorage, this, pUpdate);
}

// Operation 4: an inventory item into the trade (its index into +4).
WORD CGObjPC::StorageOp_TradeAddItem(STORAGE_UPDATE* pUpdate)
{
    BYTE bySrc = pUpdate->m_bySrcSlot;
    if (bySrc < SLOT_FIRST_INVENTORY)
        return 0x1806;
    CGItem* pItem = m_Inventory.GetItem(bySrc);
    if (!pItem)
        return 0x1809;
    if (!pItem->CanTrade())
        return 0x183A;
    if (!pItem->GetRecord()->ID64)
        return 3;
    if (pItem->IsContainerSummonerItem() == 1 && IsSummonerCOSOut(pItem))
        return 0x18B6;
    if (pItem->IsDevilSpirit() == 1 && pItem->IsAvatarPeriodValid())
        return 0x18FA;
    if (!g_pTradeMgr)
        BSAssertFail();
    WORD wResult = g_pTradeMgr->AddTradeItem(this, pUpdate->m_bySrcSlot, &pUpdate->m_bySlot);
    if (CGObjPC::IsTradeCloseError(wResult))
        GetSingleton_CTradeMgr()->CloseTradeSession(m_dwGameID, m_dwTradeID, wResult);
    return wResult;
}

// Operation 5: the trade item of index +3 goes back.
WORD CGObjPC::StorageOp_TradeRemoveItem(STORAGE_UPDATE* pUpdate)
{
    if (!g_pTradeMgr)
        BSAssertFail();
    WORD wResult = g_pTradeMgr->RemoveTradeItem(this, pUpdate->m_bySrcSlot);
    if (CGObjPC::IsTradeCloseError(wResult))
    {
        DWORD dwTradeID = m_dwTradeID;
        if (!g_pTradeMgr)
            BSAssertFail();
        g_pTradeMgr->CloseTradeSession(m_dwGameID, dwTradeID, wResult);
    }
    return wResult;
}

// Operation 0x0A: gold dropped to the ground (at most 100,000,000; a gold item of RefItemID 1 /
// 2 / 3 by the amount, reason 0x26).
WORD CGObjPC::StorageOp_DropGold(STORAGE_UPDATE* pUpdate)
{
    if (m_pLifeState[6])
        return 0x1834;
    __int64 nAmount = pUpdate->m_List.anValue[0];
    if (nAmount > 0xFFFFFFFFi64)
        return 2;
    if (nAmount <= 0)
        return 0x1829;
    if ((DWORD)nAmount > 100000000)
        return 2;
    if (nAmount > GetRecord()->RemainGold)
        return 0x180F;

    CDBTable* pTable = GetSingleton_CShardDB()->GetTable(4);
    CInstanceItem* pRecord = (CInstanceItem*)((CDBTable*)pTable)->CreateRecord();
    pRecord->InitData();
    const CDBTableInfo& info = CInstanceItem::s_TableInfo;
    DBRecord_SetColumn(pRecord, info, pRecord->Data, (int)pUpdate->m_List.anValue[0], 2);
    nAmount = pUpdate->m_List.anValue[0];
    int nRefItemID;
    if (nAmount >= 10000)
        nRefItemID = 3;
    else if (nAmount >= 1000)
        nRefItemID = 2;
    else
        nRefItemID = 1;
    DBRecord_SetColumn(pRecord, info, pRecord->RefItemID, nRefItemID, 0);
    GOBJ_POSITION pos;
    CGObjChar* pObj = CGObjFactory::CreateNPC(*(DWORD*)GetWorldID(&pos), pRecord, NULL, NULL, 1);
    if (!pObj)
    {
        pTable->FreeRecord(pRecord);
        return 2;
    }
    pUpdate->m_adwParam[1] = 0;
    pUpdate->m_adwParam[2] = 0;
    CGItem* pGold = (CGItem*)(CGObj*)pObj;
    GOBJ_PLACE place = GetPlace();
    if (pGold->DropToGround(*(DWORD*)&m_WorldContext.m_wWorldID, place.dw00, place.dw04,
                            place.wRegionID, place.x, place.y, place.z, 6) == 1)
    {
        OffsetGold(-pUpdate->m_List.anValue[0], 0x26, 1, 0);
        BackupData(0x80, 0);
        GetSingleton_CLogBuilder()->LogStorageUpdate(pUpdate);
        return 1;
    }
    GetSingleton_CGame()->RemoveObject(pObj);
    return 2;
}

// Operations 0x0B (gold out of the chest, reason 37) and 0x0C (into it, reason 33) while the
// chest is open (state byte 6 of 6).
WORD CGObjPC::StorageOp_ChestGold(STORAGE_UPDATE* pUpdate)
{
    if (!m_Chest.m_pOwner || m_Chest.m_nType == -1)
        return 3;
    if (m_pLifeState[6] != 6)
        return 0x1834;
    __int64 nAmount = pUpdate->m_List.anValue[0];
    if (nAmount <= 0)
        return 0x1829;
    BOOL bDeposit = pUpdate->m_byOperation == 0x0C;
    __int64 nLimit = bDeposit ? GetRecord()->RemainGold : m_nChestGold;
    if (nAmount > nLimit)
        return 0x180F;
    m_nChestGold += bDeposit ? nAmount : -nAmount;
    nAmount = pUpdate->m_List.anValue[0];
    OffsetGold(pUpdate->m_byOperation == 0x0C ? -nAmount : nAmount,
               4 * (pUpdate->m_byOperation != 0x0C) + 33, 1, 0);
    if (m_nChestGold < 0)
        BSAssertFail();
    if (GetRecord()->RemainGold < 0)
        BSAssertFail();
    pUpdate->m_bySlot = SLOT_NONE;
    pUpdate->m_bySrcSlot = SLOT_NONE;
    return 1;
}

// Operation 0x0D: the gold of the player's trade side.
WORD CGObjPC::StorageOp_TradeSetGold(STORAGE_UPDATE* pUpdate)
{
    if (pUpdate->m_byOperation != 0x0D)
        BSAssertFail();
    if (pUpdate->m_List.anValue[0] < 0)
        return 0x1829;
    if (!g_pTradeMgr)
        BSAssertFail();
    WORD wResult = g_pTradeMgr->SetTradeGold(this, pUpdate->m_List.anValue[0]);
    if (CGObjPC::IsTradeCloseError(wResult))
    {
        DWORD dwTradeID = m_dwTradeID;
        if (!g_pTradeMgr)
            BSAssertFail();
        g_pTradeMgr->CloseTradeSession(m_dwGameID, dwTradeID, wResult);
    }
    return wResult;
}

// Operations 0x23 (an avatar item into the inventory) and 0x24 (into the avatar inventory).
WORD CGObjPC::StorageOp_AvatarItem(STORAGE_UPDATE* pUpdate)
{
    if (pUpdate->m_byOperation != 0x23 && pUpdate->m_byOperation != 0x24)
        BSAssertFail();
    if (pUpdate->m_byOperation == 0x23)
        return DetachAvatarItem(pUpdate);
    if (pUpdate->m_byOperation == 0x24)
        return AttachAvatarItem(pUpdate);
    BSAssertFail();
    return 2;
}

// Operation 0x27: an expendable of slot +3 into the storage of the item of slot +4 (TypeID
// 3-2-3-1); without a match it is a plain inventory move (operation 0).
WORD CGObjPC::StorageOp_PushToLinkedStorage(STORAGE_UPDATE* pUpdate)
{
    CGStorage* pInventory = &m_Inventory;
    CGItem* pItem = pInventory->GetItem(pUpdate->m_bySrcSlot);
    CGItem* pHolder = pInventory->GetItem(pUpdate->m_bySlot);
    if (!pItem || !pHolder)
        return 0x1809;
    WORD wTypeID;
    if (!InstanceItem_IsTypeID(*pHolder->GetTID(&wTypeID), 2, 3, 1))
        return 2;
    if (!pHolder->IsMatchingExpendable(pItem))
    {
        BYTE bySrc = pUpdate->m_bySrcSlot;
        if (bySrc >= SLOT_FIRST_INVENTORY && bySrc < SLOT_END_INVENTORY)
        {
            BYTE byDst = pUpdate->m_bySlot;
            if (byDst >= SLOT_FIRST_INVENTORY && byDst < SLOT_END_INVENTORY)
            {
                pUpdate->m_byOperation = 0;
                return pInventory->MoveItemInside(pUpdate);
            }
        }
        BSAssertFail();
        return 2;
    }
    CGStorage* pLinked = pHolder->GetLinkedStorage();
    if (!pLinked)
        return 0x188B;
    int nSize = pInventory->m_nSize;
    if (pUpdate->m_bySrcSlot >= nSize || pUpdate->m_bySlot >= nSize)
    {
        __int64 nCharID = GetID64();
        LogPrintf(0x2000000, "Cook up slot data! [JID:%d][CharID:%d]", GetJID(), nCharID);
        BSAssertFail();
        return 3;
    }
    if (!pItem->HasID64())
        return 3;
    if (!pLinked->CanPushItem((DWORD_PTR)pItem))
        return 0x188A;
    return pLinked->PushItem((DWORD_PTR)pUpdate, (DWORD_PTR)pInventory) ? 1 : 2;
}

// Operation 0x28: a count of the storage of the item of slot +3 (TypeID 3-2-3-1) into the first
// empty inventory slot (+4); +40 the holder, +3C the new item, +44 its RefObjID.
WORD CGObjPC::StorageOp_PopFromLinkedStorage(STORAGE_UPDATE* pUpdate)
{
    CGStorage* pInventory = &m_Inventory;
    CGItem* pHolder = pInventory->GetItem(pUpdate->m_bySrcSlot);
    if (!pHolder)
        return 0x1809;
    WORD wTypeID;
    if (!InstanceItem_IsTypeID(*pHolder->GetTID(&wTypeID), 2, 3, 1))
        return 2;
    if (pHolder->GetStockCount() < (short)pUpdate->m_wCount)
        return 0x188C;
    pUpdate->m_bySlot = pInventory->FindFirstEmptySlot(13);
    if (pUpdate->m_bySlot == SLOT_NONE)
        return 0x1807;
    CGStorage* pLinked = pHolder->GetLinkedStorage();
    if (!pLinked)
        return 0x188B;
    pUpdate->m_adwParam[2] = (DWORD_PTR)pHolder;
    CGItem* pItem = pLinked->PopItemByUpdate((INT_PTR)pUpdate);
    if (!pItem || !pInventory->SetItem(pUpdate->m_bySlot, pItem))
        return 2;
    pUpdate->m_adwParam[1] = (DWORD_PTR)pItem;
    pUpdate->m_adwParam[3] = pItem->GetRefObjID();
    return 1;
}

// Operation 0x2A (0x527180, no function in the analysis): the inventory item of slot +4 must be
// a 3-2-3 item whose Data is not 255 (0x188D).
WORD CGObjPC::StorageOp_CheckItemData(STORAGE_UPDATE* pUpdate)
{
    CGItem* pItem = m_Inventory.GetItem(pUpdate->m_bySlot);
    if (pItem)
    {
        WORD wTypeID;
        if (InstanceItem_IsTypeID(*pItem->GetTID(&wTypeID), 2, 3))
            return pItem->GetRecord()->Data != 0xFF ? 1 : 0x188D;
    }
    return 2;
}

// Slot 387 (0x526AC0): the pick-up check of the item of the ID within 10 units (the result of
// CGObjChar::CanPickItem, 3 before it).
WORD CGObjPC::CheckPickItem(DWORD dwArg1)
{
    CGObj* pItem = NULL;
    DWORD dwResult = 3;
    CanPickItem(dwArg1, (WORD*)&dwResult, 10.0f, &pItem);
    return (WORD)dwResult;
}
