#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GItem.h"
#include <string>
#include <list>
#include "SR_GameServer/PotionRecovery.h"

class CGObjPC;

struct RefObjItem;
class CDateTime;
struct SIEGE_ITEM_TARGET;

// GItemExpendable.cpp: the expendable item (CGItemExpendable, TypeID 3-3: potions, scrolls,
// ammunition, summon and guild items ...) and its pool getter GObjPool_New3_3 (GObjFactory.h).

// ---------------------------------------------------------------------------------------------
// CGItemExpendable (vftable 0xAEB2B4, 331 slots; CBase vftable_4 0xAEB7E4; source
// GItemExpendable.cpp). Deleting destructor CGItemExpendable::vf01 (0x4A1C30) is compiler made.

class CGItemExpendable : public CGItem
{
public:
    // 0x49A8E0
    CGItemExpendable();
    // 0x49A940
    virtual ~CGItemExpendable();

    // 0x49A990 (shared with CGItemContainer slot 0): CGItem::Reset.
    virtual void Reset();                                       // 0
    // 0x49A880: back into the pool; logs a second delete. *ppObj becomes NULL.
    virtual void FreeToPool(CGObj** ppObj);                     // 213
    // 0x49A9A0 (shared with CGItemContainer slot 214): CGItem::Release.
    virtual void Release();                                     // 214

    virtual int HasMagParam() { return 0; }                     // 300 ReturnConst_0_6
    // 0x49A140 (both slots; shared with CGItemContainer / CGItemCOSSummoner ...): error 3.
    virtual int CheckUnequip(WORD* pwError);                    // 301
    virtual int CheckEquip(WORD* pwError);                      // 302

    // 0x49ACA0: the use of the item by its owner (a player; otherwise asserted, 2). Dispatches by
    // TypeID3 / TypeID4 to slots 307 .. 309, 327 .. 330 or the helpers; *pnCount is the stack
    // count less the used amount (1, or what slot 309 / 328 say) when the result is 1. A
    // TypeID3 9 or 15 item is used up without an effect.
    virtual WORD DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR dwArg3); // 306
    // 0x49B9F0: the scrolls (TypeID3 3; the owner must be alive) by TypeID4: 1 resurrection /
    // thief den, 2 the summon scrolls (a COS of Params[0].Desc, "_<n>" of the m_setSlot level
    // step appended, or a monster next to the first target), 3 return, 4 the static avatar,
    // 5 the 0x7025 message to the shard manager, 6 .. 9 and 11 the siege items, 10 a timed
    // job.
    virtual void UseSummonOrScroll(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3); // 307
    // 0x49B710: the potions (TypeID3 1: HP / MP potions, TypeID4 8 the cure of the body mode;
    // TypeID3 2: the status potions) with their cooldown.
    virtual void UsePotion(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3); // 308
    // 0x49C2B0: TypeID3 13 by TypeID4: 1 .. 3 a skill (Params[0]), 4 / 5 the services 3 / 9,
    // 6 resurrection, 7 the repair of the inventory, 8 the mutation of an armor (slot BYTE),
    // 9 the character model (DWORD, BYTE), 14 / 15 the data stream items (15 on the COS of a
    // summoner item), 16 the period of a 3-1-14 item, 17 the inventory expansion, 19 the
    // service of kind 11.
    virtual void UseMiscItem(CMsg* pMsg, WORD* pwResult, int* pnUsed, DWORD_PTR dwArg4); // 309

    // 0x49EDB0: NULL for a 3-3-13-15 item with bit 1 of its Params[5]; otherwise nCount
    // must be below the stack count (asserted), the stack keeps the rest and the clone
    // (slot 216) gets nCount.
    virtual CGItem* SplitStack(int nCount);                     // 312
    // 0x49EE80: the stack loses nCount (asserted below the count), returns the rest.
    virtual int DecStockCount(int nCount);                      // 313
    // 0x49A150: the stack count (record Data).
    virtual int GetStockCount();                                // 314
    // 0x49A160: sets the stack count; a negative count is asserted and becomes 0.
    virtual int SetStockCount(int nCount);                      // 315
    // 0x49A9B0: adds nDelta to the stack count, clamped to 0 .. MaxStack; returns the count.
    virtual int AddStockCount(int nDelta);                      // 316
    // 0x49EEE0: 1 for a bullet (slot 25) and bySlot 7, otherwise 0x180E.
    virtual WORD CheckEquipSlot(CGObjPC* pPC, BYTE bySlot);     // 317

    // New slots 325 .. 330.
    // 0x4A0740: the record Data equals the MaxStack of the reference item.
    virtual int IsFullStack();                                  // 325
    virtual void vf326() {}                                     // 326 nullsub_7
    // 0x49D240: the items of a pet: TypeID 1-4 / 5 / 7 an HP / MP potion of the pet (game ID
    // DWORD), 1-6 the revival of the dead pet of a summoner item (inventory slot BYTE), 1-9 its
    // HGP (COS ID DWORD), 2-7 a status potion of the pet. dwArg3 is the DWORD* that gets the
    // target's ID.
    virtual void UsePetItem(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3); // 327
    // 0x49D8F0 (TypeID4 12): Params[0] minutes more rent time of the pet of a summoner item.
    // 328
    virtual void ExtendPetRentTime(CMsg* pMsg, WORD* pwResult, int* pnArg3, DWORD_PTR dwArg4);
    // 0x49CF90: during the siege in a siege world the skill of Params[0] on an enemy (game ID
    // DWORD): not on the own guild / alliance (also of a pet's owner or a siege object).
    virtual void UseSiegeSkillOnEnemy(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3); // 329
    // 0x49CC80: the same on a damaged structure of the fortress of the owner's guild within the
    // item's Range, with the siege authority of Params[4].
    virtual void UseSiegeSkillOnStruct(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3); // 330

private:
    // The owner of the item (CGItem::m_pOwner, +0x14C): a player for every use (slot 306).
    CGObjPC* OwnerPC() const { return (CGObjPC*)m_pOwner; }

    // sub_49AA70 (item in ebx, HP out in edi): the amounts of a potion. Params[0] / [2] are
    // fixed HP / MP amounts, scaled by 1.02^(level - 1) and the parameters 1 / 2 of the owner
    // (/ 416 + 1); *pbOverTime 1. Otherwise Params[1] / [3] are percents of the maximum HP / MP
    // and *pbOverTime 0. Without any of the four nothing but the zero amounts is written.
    void GetPotionAmounts(int* pnHP, BOOL* pbOverTime, int* pnMP);
    // sub_49AC50 (item in eax, out in edi): Params[0 .. 5].
    void GetParams6(int* pnParams);
    // sub_49AFE0 (__fastcall: result, item; packet pushed): TypeID3 12, TypeID4 1 .. 3. 1: a
    // mercenary (Params[0].Desc the code name, at the owner's level) through an
    // AQ_COSManipulator; 2: the guild manager operations of Params[0] / [1] (1 or 2 each); 3: a
    // guild master item (guild level Params[2], Params[0] / 1000 and the ID go to the service
    // set as kind 2-3), logged as operation 0x51.
    void UseGuildItem(WORD* pwResult, CMsg* pMsg);
    // sub_49D890 (slot in al, item in edx, out in esi, result in edi; slot 309 / 328): the COS
    // summoner item (slot 21) in the owner's inventory slot 13 .. 111 (slot 350) whose data
    // (slot 303) has a DWORD +4; returns that DWORD with result 1. A slot out of range: 3;
    // otherwise 0x18B8. *ppItem is the slot's item (not for a slot out of range).
    DWORD_PTR FindSummonerItem(BYTE bySlot, CGItem** ppItem, WORD* pwResult);
    // sub_49ED20 (mode in al, result in ebx; reference pushed): the owner's guild (2 without);
    // mode 1 needs sub_5C5730 of the guild (0x18E5), mode 2 its absence (0x18E3); the member's
    // siege authority must share a bit with the low byte of Params[4] (0x18E6).
    BOOL CheckSiegeAuthority(BYTE byMode, WORD* pwResult, const RefObjItem* pRef);

    // The siege items of slot 307 (TypeID3 3). Each needs the siege authority of
    // CheckSiegeAuthority.
    // sub_49DC80 (packet in eax; TypeID4 6 / 7): a siege guard of the fortress (DWORD), at the
    // region (WORD) and position (3 floats) of the packet within Range of the owner; the guard is
    // the list entry (reference +0x904) of Params[0].Desc at the owner's level. TypeID4 6 needs
    // the siege running, 7 needs it stopped and the fortress below its MaxGuard.
    void SummonSiegeGuard(CMsg* pMsg, WORD* pwResult, int nTID4);
    // sub_49E0B0 (packet in eax; TypeID4 9): the same during the siege with the object of
    // Params[0].Desc itself.
    void SummonSiegeObject(CMsg* pMsg, WORD* pwResult);
    // sub_49E3F0 (packet in eax; TypeID4 8): the fortress structure of the spot (reference
    // +0xD0 entry of the packet's ID) during the siege: a 1-2-5-6 object is built, a 1-2-5-5
    // object upgrades the structure there.
    void UseFortressStructItem(CMsg* pMsg, WORD* pwResult);
    // sub_49EA20 (fortress ID in eax, spot in edi): builds the structure (below MaxBarricade).
    void BuildFortressStruct(DWORD dwFortressID, const BYTE* pSpot, const BYTE* pObj,
                             WORD* pwResult);
    // sub_49EB10 (__stdcall): the upgrade of the structure at the spot (the next object of the
    // reference +0xA34 entry of its code name) as a request of the fortress.
    void UpgradeFortressStruct(DWORD dwFortressID, const BYTE* pSpot, const BYTE* pObj,
                               WORD* pwResult);
    // sub_49E620 (__stdcall; TypeID4 11): the siege summon monster of Params[0].Desc at the
    // owner's level; Params[2] (e_SISFPI_Time) 1 / 2: during / outside the siege, Params[1]
    // (e_SISFPI_Place) 1 / 2: in / outside a siege world.
    void SummonSiegeMonster(WORD* pwResult);

public:
    // Former free functions (R4b, CGItemExpendable placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGItemExpendable.
    // sub_49EF00 (pet in eax, item in edi): the minutes of rent the item adds (the stack count, at
    // most the minutes left) to *pnMinutes; *pdtEnd moves on by them.
    // 0x49EF00
    static CDateTime* GetRentExtension(CGObj* pCOSObj, CGItem* pItem, int* pnMinutes,
                                       CDateTime* pdtEnd);
    // sub_49EFC0 (pet in eax): 3 unless the pet has slot 271 and the item is a 3-3-13-15 with bit 1
    // of Params[5]; otherwise 2 with at most two minutes of rent left, else 1.
    static WORD CheckRentTime(CGObj* pCOSObj, CGItem* pItem, const RefObjItem* pRef); // 0x49EFC0
    // sub_49F090 (__stdcall): the data streams of the item (BCS1 PSU1 BFI1 UIL1 UIU1 USU1 UQL1 USL1)
    // allow its use on the target (NULL: the owner): 1, 0x1894 when it is in effect already, 2 / 3
    // / 5 otherwise.
    WORD CheckDataStreams(CGObj* pTarget);                  // 0x49F090
    // sub_49F590 (__thiscall on the player, NULL for the owner of the item; CGItemExpendable::vf309):
    // the data stream tags of the item (RefObjItemLinkTables::mapAll): each registers a timed job
    // of the player (UIU1 3-3-13 TypeID4 4 kind 3, 3-3-3-10 kind 10; USU1 / PSU1 kind 0; the
    // others kind 5) and tells the timed job manager. 1 after the last tag, 2 / 5 / 6292 on failure.
    WORD UseDataStreams(CGObjPC* pPC, int* pnMinutes);      // 0x49F590
    // sub_49FF20 (amount in ebx, player in esi; CGItemExpendable::vf309, CUsedItemLimit::vf07): the
    // resurrection scroll: a dead player is brought back (sub_4DF290), gets dwExpRate percent of
    // the lost experience (+0x1CE0, halved in a free battle state) and dwAmount HP / MP or
    // dwRecoverRate percent of the maximum. 6279 when the player is not dead.
    // 0x49FF20
    static WORD UseResurrection(DWORD dwAmount, CGObjChar* pPC, DWORD dwExpRate,
                                DWORD dwRecoverRate);
    // sub_4A00C0 (packet in eax, player in ebx, Params[0] / [1] pushed; CGItemExpendable::vf307
    // TypeID4 3, CUsedItemLimit::vf07): the return scroll. The packet holds the kind: 2 / 3 the
    // return points A / B, 7 an optional teleport (its DWORD ID follows).
    static WORD UseReturnScroll(CMsg* pMsg, CGObjPC* pPC, int nParam0, int nParam1); // 0x4A00C0
    // sub_4A0380 (player in ebx; Params[0] / [1] and the descriptions of Params[2] / [3] pushed;
    // vf307 TypeID4 1, CUsedItemLimit::vf07): the resurrection ("RESURRECT") or thief den
    // ("THIEFDEN", the teleport of the object named by Params[3]) scroll.
    // 0x4A0380
    static WORD UseResurrectScroll(CGObjPC* pPC, int nParam0, int nParam1,
                                   const std::string* pDesc2, const std::string* pDesc3);
    // sub_4A05B0 (player in esi; CUsedItemLimit::vf07): the check of the Hwan item: 2 without a
    // player, 6281 dead, 6350 body mode 1, 6206 with RemainHwanCount 5, else 1.
    static WORD CheckHwanItem(CGObjChar* pPC);              // 0x4A05B0
    // sub_4A0600 (player in edi; CUsedItemLimit::vf07): the check, then slot 300 and sub_4E4D00.
    static WORD UseHwanItem(CGObjChar* pPC, BYTE byValue);  // 0x4A0600
    // sub_4A0650 (item in edi; CGItemExpendable::vf307 TypeID4 10): a timed job of the item
    // (Params[0] seconds, Params[1], Params[2]); 6292 when the owner has it already.
    static void UseTimedJobItem(CGItem* pItem, WORD* pwResult); // 0x4A0650
    // sub_4A0780 (player in ecx, item in ebx; CGItemExpendable::vf306): registers the item in the
    // player's collection book (6168 when it is there, 2 on failure) and logs operation 243.
    static void RegisterCollectionBook(CGObjChar* pPC, CGItem* pItem, WORD* pwResult); // 0x4A0780
    // sub_4A08E0 (__stdcall; CGItemExpendable::vf306): the instance world entry item: the world of
    // Params[1].Desc for the levels Params[2] .. Params[3]; Params[5] 7 needs the party master.
    // 0x4A08E0
    static void __stdcall EnterInstanceWorld(CGItem* pItem, CGObjChar* pPC, WORD* pwResult);
    // rewrite helper
    static BOOL CheckSiegeTarget(CGObj* pOwner, const SIEGE_ITEM_TARGET& target,
                                 const RefObjItem* pRef, WORD* pwResult);
    static const BYTE* FindParamObj(const RefObjItem* pRef, WORD* pwResult); // rewrite helper
    static BOOL Is3_3_13_15(WORD wTypeID);                  // rewrite helper
    // rewrite helper
    static BOOL IsInRange(CGObj* pOwner, const Vector3* pPos, const WORD* pwRegion, WORD wRange);
    static const GOBJ_PLACE* Place(CGObj* pObj);            // rewrite helper
    static void ReadSiegeTarget(CMsg* pMsg, SIEGE_ITEM_TARGET* pTarget); // rewrite helper
    static CDateTime RentEnd(CGObj* pCOSObj);               // rewrite helper
    static DWORD WorldRegion(CGObj* pObj);                  // rewrite helper
};

// sub_49A840 (GObjFactory.h): an expendable from the pool (grown when empty; the pool's in-use
// count 0xCCF02C), Reset (slot 0) and marked alive (+0x140).

// ---------------------------------------------------------------------------------------------
// The pool of the expendables (0xCCEFF0; dynamic initializer sub_4A0B50, atexit sub_4A0C20).

extern CChunkAllocatorST<CGItemExpendable> g_GItemExpendablePool;

// ---------------------------------------------------------------------------------------------
// Searches of the service set of a player (slot 374, OpenMarket.h).

class CTimedJobManager;

class CTimedJob;

// sub_655BE0: CTimedJobManager::AddJob (TJ_CharParamKeeper.h); the service set is the
// player's timed job manager.

// sub_656570: CTimedJobManager::HasJobOfCategory (TimedJob.h).

// ---------------------------------------------------------------------------------------------
// Defined by the CGObjPC part (GS34 .. GS36: 0x4E0AB0 .. 0x4EF450) and GS24 / GS25.

class CGObjChar;

// sub_4E4D00: CGObjPC::AddHwanCount (GItemExpendableUse.h). sub_4A56C0 (the status block +0xD30):
// CGCharAbnormalStatusMgr::CureStatus (GCharAbnormalStatusMgr.h).

// GS24 (GItemExpendableUse.h, GameRefDataLookup.h, PCStaticAvatar.h): the use helpers of the
// expendables, the reference data lookups and the static avatar (included by the .cpp).

// Provided by GS74 / GS76 / GS22 / GS24 and the guild manager part (0x5C7600 ..), for slot 306.
class CGuildCommon;

class CGuildManager;

class CCallUserMgr;

// GObjPC_GetGuild: GObjPC.h.

// sub_5B9E00: CGObjPC::RequestGuildRecall (GObjPC.h, Party.cpp).

// CMsg_ReadStruct323_Either (buffer in eax, packet in esi): the 0x104-byte block of the packet.
// GuildMsg_ReadStruct323: CMsg::Read<CDE_ITEM> (CMsg_ReadStruct323_Either 0x4A1B20, the 0x104-byte block; LINKGAP pass 3).

// sub_5C7600 / sub_5C7690 / sub_5C7710 / sub_5C77D0: CGuildManager::RegisterGuildCrest /
// UnregisterGuildCrest / RegisterAllianceCrest / UnregisterAllianceCrest, sub_5C7CC0
// CGuildManager::ToItemResult, sub_5C5730 CGuild::HasFortress (Guild.h).

// GuildMember::GetSiegeAuthority (member in eax; GS74).
struct GuildMember;

// CGObjPC slot 360, +0xC0C (GObjPC_IsCasting, CGObjPC::GetC0C), sub_4EB2C0 CGObjPC::CanSummonCOS:
// GItemCOSSummoner.h. sub_4959D0 CGObjPC::IsInFreeBattleTeam, slot 336: GItemEquip.h.

// sub_44B4B0 (TypeID pointer): the TypeID of a summonable COS.
// TypeID_Is44B4B0: RefTypeID_Is (bionic, 1, 2, 3; sub_44B4B0 is its instance, rizin: bit 1, 0x1C = 4, 0x60 = 0x40, 0x780 = 0x180; LINKGAP pass 3).

class CGuild;

struct sDataStream;

struct GOBJ_PLACE;

// ---------------------------------------------------------------------------------------------
// Provided by GS24 (pending there: 0x4A00C0, 0x4A0380), GS26, GS31, GS35 .. GS42, GS63, GS76
// and the siege part (GS83 ..) for slot 307.

class CSiegeFortress;

class CGameWorldMgr;

struct RefSiegeFortress;

// sub_4A0380 CGItemExpendable::UseResurrectScroll, sub_4A00C0 CGItemExpendable::UseReturnScroll:
// GItemExpendableUse.h.

// sub_4B16A0 (GS26): CGObjChar::ReadChatText (GObjChar.h).

// sub_4F0A00 (GS36): CGObjPC::NotifyIfBlocked (FleaMarket.h).

// sub_59F020: CGCharSkillBlock::EndBuff (ZoeZoeRnd.h).

// sub_5F6C90: CGameWorldMgr::Sub5F6C90 (GameWorldMgr.h).

// sub_62A520 (fortress in eax): the reference row of the fortress.
// CSiegeFortressCommon::GetRef (SiegeFortress.h).
// sub_620450 / sub_6203E0 (fortress in eax): the counts of the guards / of the barricades.
// CSiegeFortress::CountGuards (SiegeFortress.h).
// CSiegeFortress::CountBarricades (SiegeFortress.h).
// sub_62A3F0 (fortress in eax): the structure object of the spot ID, NULL without one.
// CSiegeFortressCommon::FindStruct (SiegeFortress.h).
// sub_620270 (fortress in eax): TRUE when the guild may not ask for the upgrade.
// CSiegeFortress::Sub620270 (SiegeFortress.h).
// Initialize_13 (0x621ED0; fortress in ecx, position in eax): spawns a guard.
// CSiegeFortress::SpawnGuard (SiegeFortress.h).
// Initialize_20 (0x6226B0; fortress in eax): builds the structure of the spot.
// CSiegeFortress::BuildStruct (SiegeFortress.h).
// sub_4CED70 SiegeFortressStruct::Alloc (GObjSiegeStruct.h): a new structure block (+4 set to
// 1); Initialize_23 (0x6228F0; fortress in eax): queues the request of the player.
// Slot 402 (+0x648): CGObjSiegeStruct::GetRefEventStructID (the spot ID of a structure) /
// CGObjSiegeObject::GetOwnerGuildID (GObjSiegeStruct.h / GObjSiegeObject.h).
// CSiegeFortress::AddRequest (SiegeFortress.h).

// Provided by GS21 / GS24 / GS28 / GS36 / GS41 and the service items for slot 309.
class CGStorage;

struct ITimedJobCommonData;

// sub_491890 CGItem::UseRepairCount: GItem.h. sub_4B84F0 CGStorage::FindItemSlotFrom: GStorageOP.h.

// sub_49F590 (target in ecx, NULL: the owner): CGItemExpendable::UseDataStreams
// (GItemExpendableUse.h).

// DB_Update_CHAR (0x4EFE50, GS36; RefObjID in ebx): the model and scale of the player's
// character.
WORD DB_Update_CHAR(DWORD dwRefObjID, CGObjPC* pPC, BYTE byScale);

// CGObjPC slot 312 (+0x4E0, CGObjPC::OffsetItemDurability): repairs the item of the inventory
// slot by nDelta; 1 on success.

// CGObjPC slot 375 (+0x5DC): GObjPC_FindCOS (AQTimedJob.h).

// The record slots 13 (+0x34) / 28 (+0x70) of a service are ITimedJobCommonData::SetTimeToKeep /
// GetTimeToKeep; sub_655640 (the time left) is CTimedJob::GetRemainSeconds (LINKGAP pass).

// Provided by GS35 .. GS41 (CGObjChar / CGObjPC) for slot 327.
// CGObjChar slot 270 (+0x438); slot 271 (+0x43C): CGObjChar::IsSilkPet (AQGameJobs.h).
// GObjChar_Slot270: CGObj::IsGoldPet (slot 270, 0x4838E0; LINKGAP pass 3).

// sub_4FC0C0 (the COS list +0x1CE8): CGObjPC_COSManager::FindCOS.

// CGObjChar slot 405 (+0x654): GObjChar_Slot405 (GSkillObject.h).

// sub_59B840: CGCharSkillBlock::UseSkillOnTarget (ZoeZoeRnd.h).

// ---------------------------------------------------------------------------------------------
// The checks of the data stream items, for sub_49F590 (GS24).

class CDateTime;

namespace Quest { class CQuestManager; }

// sub_864AA0 is sDataStream::GetStatusKind (ServerCommon\RefDataMisc.h, chunk 119).

// sub_650D40 (skill ID in eax, target in ebx): CTJ_SkillKeeper::CanEngage (TJ_SkillKeeper.h).
// sub_580900 is Quest::CQuestManager::FindQuestByName (GItemExpendableUse.h; it returns the quest data,
// NULL without one).


class CDateTime;

class CGItem;

class CGObjChar;

class CGObjPC;

class CReferenceData;

class CGameWorld;

class CGameWorldMgr;

class CMsg;

struct sDataStream;

struct RefSkill;

struct sGameWorldCreateParam;

namespace Quest { class CQuestManager; }

// GItemExpendableUse.cpp: the use of expendable items (CGItemExpendable slots 306 .. 309 and
// CUsedItemLimit::vf07, GS23): the checks and effects by item type. The results are the
// error codes of the item use answer (1: success, 2: failed, 0x18xx: the reason).

// ---------------------------------------------------------------------------------------------
// Provided by GS23 (CGItemExpendable) / GS21 (CGItem) / GS34 .. GS41 (CGObjPC) / GS77

// sub_49A260 CTimedJobManager::HasCharParamJob, sub_49A390 CGObjPC::RegisterTimedJob: GItemExpendable.h.
// CGObjPC slot 374 (+0x5D8), the timed job manager: OpenMarket.h->vf374().

// CGItem slot 319 (+0x4FC, CGItem::vf319 0x48F6D0): CGItem::GetSerial, GItem.h.

// sub_5F7440 (player in ecx, manager in edx): creates the instance world of the parameters and
// moves the player in; 1 on success, 7 when the world is full.
// CGameWorldMgr::CreateInstanceWorld: GameWorldMgr.h.

// ---------------------------------------------------------------------------------------------
// For sub_49F590, sub_4A00C0 and sub_4A0380

// sub_49F090 CGItemExpendable::CheckDataStreams, sub_49EF00 CGItemExpendable::GetRentExtension:
// GItemExpendable.h.

// sub_864AA0 (the status kind of a BCS1 stream by its name): sDataStream::GetStatusKind
// (ServerCommon\RefDataMisc.h, chunk 119).

// sub_495690 CReferenceData::FindSkillByCodeName (the skill: DWORD +4 its ID, +0x280 the
// pointer to its duration in ms): GItemMonsterCapsule.h. sub_4B84F0 (inventory +0x1C10 in esi):
// CGStorage::FindItemSlotFrom, GStorageOP.h.

// Provided by GS91: slot 5 (+0x14) of the timed job manager of a player (8 arguments pushed):
// the notice of an item timed job (0x79 / 0x6E).
// TimedJobMgr_NotifyItemJob: CTimedJobManager::LogItem (slot 5, CTimedJobManagerForPC 0x6568A0; asm 0x49FDBC: 0x79 / 0x6E, slot, value, reference ID, tag, 0, ID, 0; LINKGAP pass 3).
// Provided by GS76: sub_5F6C90 (manager in ecx, position DWORD pushed): slot 30 (+0x78) of the
// game world of the position's world ID (asserted FALSE without one); a world the item may not
// be used in.
// CGameWorldMgr::Sub5F6C90: GameWorldMgr.h.
// Slot 21 (+0x54) of a game world (CGameWorld: 1; CDataDrivenGameWorld 0x60A230): FALSE with
// the error code in *pdwResult when the player may not go there: CGameWorld::CanEnter
// (GameWorld.h).


class CGObjChar;

class CPotionRecovery
{
public:
    typedef std::list<POTION_RECOVERY> RecoveryList;

    // sub_49A4A0 (recovery in esi): Clear, then the owner.
    void Init(CGObjChar* pOwner);
    // sub_49A4C0 (recovery in eax): empties both lists.
    void Clear();
    // sub_49A510 (__stdcall): one tick of the first entry of each list (the entry is dropped
    // after its last tick); the owner gets the amounts back (flags 0x20) when either is
    // positive.
    void Tick();
    // sub_49A5B0 (__stdcall). bOverTime: a fifth of each amount is given at once and queued
    // for 4 more ticks (HP when HP plus the queue does not exceed the maximum, MP only when it
    // stays below). Otherwise the amounts are given at once and the queued entries that would
    // overflow the maximum are dropped (the whole list when the amount alone overflows).
    void Add(BOOL bOverTime, int nHP, int nMP);

private:
    // j_STL_list_Xinvarg_21 (index in ecx, recovery in edx): what the list still gives.
    int GetQueued(int nIndex);

public:
    RecoveryList    m_list[2];          // +00 HP, +0C MP
    CGObjChar*      m_pOwner;           // +18
};

C_ASSERT(sizeof(CPotionRecovery) == 0x1C);
