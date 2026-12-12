#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GItem.h"
#include "SR_GameServer/GStorageOP.h"

struct RefObjItemRange;

// The equipment item (RTTI CGItemEquip, vftable 0xAEA9EC, 326 slots, 0x1E8 bytes; TypeID 3-1,
// pool getter sub_4959F0): the durability and the stats rolled from the reference ranges, the
// variance of the record (5 bits per stat), the plus and the magic parameters.
class CGItemEquip : public CGItem
{
public:
    // CGItemEquip::ctor (0x495A90)
    CGItemEquip() {}
    // sub_495AF0 (deleting 0x49A080 through the vector deleting destructor sub_499B10, GS23)
    virtual ~CGItemEquip() {}

    // CGItemEquip::vf00 (0x495B40)
    virtual void Reset();                                                   // 0
    // CGItemEquip::vf54 (0x497340)
    virtual int CanRepair();                                                // 54
    // CGItemEquip::vf212 (0x495C00)
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);                    // 212
    // CGItemEquip::vf213 (0x495A30)
    virtual void FreeToPool(CGObj** ppObj);                                 // 213
    // CGItemEquip::vf214 (0x495BE0)
    virtual void Release();                                                 // 214
    // CGItemEquip::vf300 (0x495910): the item has magic parameters.
    virtual BOOL HasMagParam();                                             // 300
    // CGItemEquip::vf301 (0x497510)
    virtual BOOL CheckUnequip(WORD* pwResult);                              // 301
    // CGItemEquip::vf302 (0x497630)
    virtual BOOL CheckEquip(WORD* pwResult);                                // 302
    // CGItemEquip::vf306 (0x497F20, "CGItemEquip::DoJob")
    virtual WORD DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR nArg3);              // 306
    // ReturnConst_1_3 (0x5ECFD0)
    virtual BOOL GetStockCount() { return TRUE; }                           // 314
    // ReturnConst_1_4 (0x677A00)
    virtual BOOL SetStockCount(int nArg1) { return TRUE; }                  // 315
    // CGItemEquip::vf317 (0x497070): the item may go to equipment slot bySlot of the player.
    virtual WORD CheckEquipSlot(CGObjPC* pPC, BYTE bySlot);                 // 317
    // CGItemEquip::vf318 (0x4972C0)
    virtual BOOL IsCompatibleWith(CGItem* pOther);                          // 318
    // CGItemEquip::vf323 (0x495960): the reference item belongs to a set.
    virtual BOOL IsSetItem();                                               // 323
    // CGItemEquip::vf325 (0x498060): the use of an avatar item (TypeID3 14, TypeID4 1).
    virtual void ActivateAvatarItem(DWORD_PTR nArg1, WORD* pwResult, DWORD_PTR nArg3); // 325

    // sub_495980 (item in esi): the broken flag (never for accessories and slots 277 / 284).
    void SetBroken(BOOL bBroken);
    // sub_495CA0 (byExtra in al): the stats from the reference item and the magic parameters;
    // the durability of the record is cut to the new maximum (not for TypeID3 14).
    void UpdateStats(BYTE byExtra);
    // sub_496D90 (item in eax; CGObjPC slot 312): the durability changed by nDelta, clamped to
    // the maximum; returns the new durability.
    int ChangeDurability(int nDelta);
    // sub_496E60 (__stdcall; sub_4C7AF0): the points of a repair for nGold (into *pnRepair) and
    // the price; *pwResult 1 or the error.
    DWORD CalcRepair(__int64 nGold, int* pnRepair, WORD* pwResult);
    // sub_4973F0 (item in edi; CEnchant slot 10, CEnchant_EnchantAttrStone slot 9): the variance
    // of stat nIndex, then the stats and the UPDATE of the record.
    BOOL SetVariance(unsigned int nIndex, int nValue);

private:
    // sub_495D10 (index in esi): the variance of stat nIndex (5 bits) / 31.
    float GetVariance(unsigned int nIndex);
    // One stat of sub_495D60: L + (U - L) * variance + Inc * the plus.
    float CalcStat(const RefObjItemRange& range, float fInc, float fOptLevel,
                   unsigned int nVariance);
    // sub_495D60 (item in ebx, byExtra in al): the stats of the reference ranges.
    void CalcBaseStats(BYTE byExtra);
    // sub_496A70 (item in esi): the magic parameters on the durability, ER and HR.
    void ApplyMagParams();

public:
    BOOL            m_bBroken;          // +190 durability 0 (stats count as 0)
    int             m_nMaxDurability;   // +194
    float           m_fPD;              // +198
    float           m_fER;              // +19C
    float           m_fPAR;             // +1A0
    float           m_fBR;              // +1A4
    float           m_fMD;              // +1A8
    float           m_fMAR;             // +1AC
    float           m_fPDStr;           // +1B0
    float           m_fMDInt;           // +1B4
    float           m_fPAttackMin;      // +1B8
    float           m_fPAttackMax;      // +1BC
    float           m_fMAttackMin;      // +1C0
    float           m_fMAttackMax;      // +1C4
    float           m_fPAStrMin;        // +1C8
    float           m_fPAStrMax;        // +1CC
    float           m_fMAIntMin;        // +1D0
    float           m_fMAIntMax;        // +1D4
    float           m_fHR;              // +1D8
    float           m_fCHR;             // +1DC
    DWORD           m_dwRentState;      // +1E0 3 after slots 0 / 214, sub_492680 after 212
    DWORD           m_dw1E4;            // +1E4

    // 0xCCEF90 (CChunkAllocatorST ctor sub_499390, exit function sub_499460).
    static CChunkAllocatorST<CGItemEquip> s_Pool;

public:
    // Former free functions (R4b, CGItemEquip placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // sub_498020 (result in esi, item in edi; sub_4E3760): the abilities of the plus, then the magic
    // options of the plus (only when the first part gives 1).
    void AttachOptLevelBonus(WORD* pwResult);               // 0x498020
    // NoOp_2 (0x498050, item in ecx; CGAvatarInventoryOP slot 37): the magic options of the plus are
    // taken off again.
    void DetachOptLevelBonus(WORD* pwResult);               // 0x498050
    // sub_498160 (__stdcall): every ability row of the item's RefItemID / OptLevel through sub_498690
    // (its magic option code, value and level); 0x1811 on a missing row or option, otherwise 1.
    WORD AttachAbilityByItemOptLevel();                     // 0x498160
    // sub_498370 (item in ecx): the magic options of the RefItemID / OptLevel onto the owner's
    // parameter block (+0xA30); 2 for an unknown key, 0x1811 without a record.
    WORD AttachMagicOptByItemOptLevel();                    // 0x498370
    // sub_4984C0 (item in ecx): the same options taken off the owner's parameter block.
    WORD DetachMagicOptByItemOptLevel();                    // 0x4984C0
    // sub_498690 (option code in eax, value in edx; CAlchemyMagicOptionOP slot 3, CSetMagicOptionOP
    // slot 3, sub_498160): one magic option of the item on the owner's parameter keeper (+0x1EC) and
    // parameter block (+0xA30); dwMLevel stands in for a 0 value of "str" / "int", pTarget is the
    // source of "rals" and the target of "reis". An unknown code asserts.
    void ApplyMagicOptParam(DWORD dwCode, int nValue, DWORD dwMLevel, void* pTarget); // 0x498690
    // sub_4992E0 (item in ebx, manager in eax; CGPCInventoryOP slot 42, sub_4E3760): the item ability
    // handler of nType (1: slot 3; 2: slot 3 for a set item, else nothing; 3: slot 6 for nOp 1, slot
    // 7 for nOp 2) with the owner and the item. 2 without a handler.
    WORD ApplyItemAbility(void* pAbilityMgr, int nType, int nOp); // 0x4992E0
};

C_ASSERT(FIELD_OFFSET(CGItemEquip, m_bBroken) == 0x190);
C_ASSERT(FIELD_OFFSET(CGItemEquip, m_fPAttackMin) == 0x1B8);
C_ASSERT(FIELD_OFFSET(CGItemEquip, m_fCHR) == 0x1DC);
C_ASSERT(sizeof(CGItemEquip) == 0x1E8);
C_ASSERT(FIELD_OFFSET(CChunkAllocatorST<CGItemEquip>, m_FreeQue) == 0x10);

// ---------------------------------------------------------------------------------------------
// Provided by the player parts (CGObjPC)

// slot 336 (+0x540)
// GObjPC_IsRiding: CGObjChar::IsRiding (slot 336).

// ---------------------------------------------------------------------------------------------
// The abilities and magic options by the plus of the item (RefAbilityByItemOptLevel /
// RefMagicOptByItemOptLevel) and the item abilities (GItemEquip.cpp).

class CReferenceData;
class CGObjChar;

// RemoveParamKeeperItemEntry (0x497830, __stdcall; CGPCInventoryOP slot 42, sub_4E3760): the
// stats of an equipped item into the parameter keeper of the player (+0x1EC); a broken item gives
// 0 (the physical defence excepted). FALSE for an item that is not equipment, has no owner or is
// broken.
BOOL RemoveParamKeeperItemEntry(CGItemEquip* pItem, CGObjPC* pPC);

// ---------------------------------------------------------------------------------------------
// Provided by the reference data / parameter / ability parts

// sub_6BEDB0 / sub_6BED10 are CReferenceData::FindItemOptLevelRows134 / ...128
// (ServerCommon/ReferenceData.h).
// sub_59EA40 / sub_59EAC0: CGCharSkillBlock::AddGrantedSkill / RemoveSkill (GCharSkillBlock.h)
// on the skill block of the item's owner (+0xA30).
// ParamKeeper_SetEntry (sub_4B3510) / ParamKeeper_GetBaseModifier (sub_4B3830): GParamKeeper.h.
// sub_59DE70 is CGCharSkillBlock::AddItemResist (ZoeZoeRnd.h).
// sub_4AB390 is CGObjChar::GetBindingOptionOP; the handler's slots 3, 6 and 7 are
// IBindingOptionOP::Apply / PutOnTheBindingItem / PutoutTheBindingItem (BattleArenaInfoFlag.h).
