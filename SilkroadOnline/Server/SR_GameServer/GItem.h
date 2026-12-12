#pragma once

#include <winsock2.h>
#include <windows.h>

#include <string>
#include <vector>

#include "ServerCommon/InstanceRecords.h"
#include "SR_GameServer/GObj.h"

class CByteStream;
class CMsg;
class CGItem;
class CGObjChar;
class CGObjPC;
class CGStorage;
struct CharData;
struct RefObjItem;
struct mfunc_desc;
struct RefMagicOptGroupByName;
struct RefMagicOptLevel;

// ---------------------------------------------------------------------------------------------
// CGItem (vftable 0xAE9384, 325 slots; CBase vftable 0xAE989C, 0x190 bytes): the base of the
// game items (CGItemEquip, CGItemExpendable, CGItemContainer). Runtime class 0xADEB90 ("CGItem",
// size 0x190, no factory, base CGObj). The record (+0x34) is a CInstanceItem.

class CGItem : public CGObj
{
    BS_DECLARE_RUNTIME_CLASS(CGItem)                    // CBase slot 0 (0x48F740)

public:
    // CGItem::ctor (0x48F750)
    CGItem();
    // CGItem::dtor (0x48F800; deleting 0x492720 through the CBase thunk)
    virtual ~CGItem();

    // sub_48F8A0
    virtual void Reset();                                                   // 0
    // CGItem::vf172 (0x48FA30): the place is fitted by the map first (sub_530A00).
    virtual BOOL EnterWorld(DWORD dwWorldRegion, GOBJ_PLACE place, GOBJ_PLACE place2, float f,
                            DWORD dwFlag);                                  // 172
    // CGItem::vf211 (0x48F9B0): an item on the ground.
    virtual void Update(float fElapsed);                                    // 211
    // CGItem::vf212 (0x48F930): dwArg5 is a list of binding options, NULL without one.
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);                    // 212
    // CGItem::vf214 (0x48F8F0)
    virtual void Release();                                                 // 214
    // CGItem::vf217 (0x48FB30)
    virtual void LeaveWorld();                                              // 217
    // CGItem::vf223 (0x48F670)
    virtual void SetID64(__int64 nID64);                                    // 223
    // CGItem::vf224 (0x48F6C0)
    virtual __int64 GetID64();                                              // 224
    // 0x490210 (the code of CGObj::vf219): slot 124 with (2, 0xFF, 0).
    virtual BYTE SetSpawnLifeState();                                       // 226
    // CGItem::vf293 (0x48FC10)
    virtual void WriteStateToStream(CByteStream* pStream, int nMode);       // 293
    // CGItem::vf294 (0x48FB60)
    virtual void WriteToStream(CByteStream* pStream, int nMode);            // 294

    virtual int HasMagParam() = 0;                                          // 300
    virtual int CheckUnequip(WORD* pwError) = 0;                            // 301
    virtual int CheckEquip(WORD* pwError) = 0;                              // 302
    // 0x559C70; CGItemCOSSummoner returns its CharData (+0x190).
    virtual CharData* GetCharData() { return NULL; }                        // 303
    virtual void RefreshEngagedCOS(std::vector<CharData>* pvecData) {}      // 304 0x9BF500
    // 0x66B100 (returns 0; no caller uses it).
    virtual void ReleaseCharData() {}                                       // 305
    // CGItem::vf306 (0x491750): asserts, 2. The use of the item by its owner: *pnCount gets the
    // stack count left, pMsg is the use packet (CGItemExpendable, GS23).
    virtual WORD DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR dwArg3);             // 306
    // CGItem::vf307 (0x491760, also slot 308): asserts.
    virtual void UseSummonOrScroll(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3); // 307
    virtual void UsePotion(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3);       // 308
    // CGItem::vf309 (0x491770): asserts.
    virtual void UseMiscItem(CMsg* pMsg, WORD* pwResult, int* pnUsed, DWORD_PTR dwArg4); // 309
    // CGItem::vf310 (0x48FC70): pPicker picks the item up into the slot.
    virtual int PickUp(BYTE bySlot, CGObjChar* pPicker);                    // 310
    // CGItem::vf311 (0x48FDF0): the item is dropped around the position.
    virtual int DropToGround(DWORD dwWorldRegion, DWORD_PTR dwPlace00, DWORD_PTR dwPlace04,
                             WORD wRegionID,
                      float x, float y, float z, DWORD dwFlag);             // 311
    // CGItem::vf312 / vf313 (0x48F650 / 0x48F660): assert, 0 / 1. Slot 312 splits nCount of a
    // stack into a new item (NULL when it fails; CGStorageOP::SplitItemTo).
    virtual CGItem* SplitStack(int nCount);                                 // 312
    virtual int DecStockCount(int nCount);                                  // 313
    // The stack count of an expendable (CGItemExpendable).
    virtual int GetStockCount() = 0;                                        // 314
    virtual int SetStockCount(int nArg1) = 0;                               // 315
    virtual int AddStockCount(int nCount) { return 1; }                     // 316 0x677A00
    // CGItem::vf317 (0x4903E0): the error 0x180E.
    virtual WORD CheckEquipSlot(CGObjPC* pPC, BYTE bySlot) { return 0x180E; } // 317
    virtual BOOL IsCompatibleWith(CGItem* pOther) { return 0; }             // 318 0x537ED0
    // CGItem::vf319 / vf320 (0x48F6D0 / 0x48F6E0): Serial64 of the record.
    virtual __int64 GetSerial();                                            // 319
    virtual void SetSerial(__int64 nSerial);                                // 320
    // CGItem::vf321 (0x48F990): the owner (a character or a storage owner).
    virtual void SetOwner(CGObj* pOwner);                                   // 321
    // CGItem::vf322 (0x495950): the value +0x15C.
    virtual void SetItemLock(int nValue);                                   // 322
    virtual int IsSetItem() { return 0; }                                   // 323 0x559C70
    // CGItem::vf324 (0x4926A0): the record has rent info with a rent type.
    virtual BOOL IsRentItem();                                              // 324

    // sub_4901C0 (item in eax; slot 211, sub_4E9480): the pick-up right of m_dwPickOwnerJID ends
    // (0x304D to the region).
    void ReleasePickOwner();
    // sub_4909C0 (slot 293): the Rarity of the reference object, bit 0 set by slot 300.
    BYTE GetRarityFlags();

    CInstanceItem* GetRecord() { return (CInstanceItem*)m_pRecord; }

public:
    CGObj*              m_pOwner;               // +14C slot 321
    DWORD               m_dwPickOwnerJID;       // +150 only the player of this JID may pick it up
    DWORD               m_dwOwnerID;            // +154 the game ID of m_pOwner
    float               m_fPickOwnerTime;       // +158 the pick-up right ends after 30 seconds
    DWORD               m_dwItemLock;           // +15C slot 322
    __int64             m_nID64;                // +160 the ID64 before slots 212 / 223
    __int64             m_nSerial;              // +168 the Serial64 before slot 320
    std::string         m_strDropper;           // +170 the name of who dropped it (slot 311)
    BYTE                m_byLifeState;          // +18C (CGObj +0x30 points here)
    BYTE                m_by18D;                // +18D
    BYTE                m_pad18E[2];            // +18E

public:
    // Former free functions (R4b, CGItem placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGItem.
    // sub_459C50 (item in eax): the name of the creator.
    const char* GetCreaterName();                           // 0x459C50
    // sub_459C70 (item in esi, __stdcall): the OptLevel; with bTotal the binding option sum
    // (type 2), byExtra and the value of the magic parameter 'nier' are added (BYTE arithmetic).
    BYTE GetOptLevel(BOOL bTotal, BYTE byExtra);            // 0x459C70
    // sub_459CF0 (item in ecx): the BYTE sum of nOptValue of the binding options of type 2.
    BYTE SumBindingOptionValues2();                         // 0x459CF0
    // sub_459D30 (item in eax): MagParamNum; above 12 it is logged and asserted (and returned).
    BYTE GetMagParamNum();                                  // 0x459D30
    // sub_459D60 (item in eax): the item has a database ID (ID64 != 0).
    BOOL HasID64();                                         // 0x459D60
    // sub_459D80 (item in eax): MaxStack of the reference item (asserts that it is resolved).
    int GetMaxStack();                                      // 0x459D80
    // sub_471880 (item in eax; CGItemEquip::vf302): ReqLevel i (asserted below 4) of the reference
    // item, 0 when its ReqLevelType is negative.
    BYTE GetReqLevel(BYTE byIndex);                         // 0x471880
    // sub_4775A0 (item in ecx; the enchant / bless operations, CGItemExpendable::vf309, the open
    // market): the degree of the reference item. ItemClass 0 is 0; an equipment (slot 33) has
    // three classes per degree ((ItemClass - 1) / 3 + 1), any other item returns ItemClass.
    int GetDegree();                                        // 0x4775A0
    // sub_490230 (pDest in ebx; pSrc, out pushed; CGItem::vf310, CGStorageOP::vf19, sub_4B2890): TRUE
    // when pSrc can be merged into the stack pDest (both expendables of the same reference object,
    // pDest below MaxStack, the same creator for a specialty, no 3-3-13-15 item with the reference
    // bit 0x340 & 2, the same rent); *pnCount is the count that fits (at most pSrc's count).
    BOOL GetMergeCount(CGItem* pSrc, int* pnCount);         // 0x490230
    // sub_490390 (item in esi; sub_4E9C40): an equipment for which slot 277 or 284 is 1, or whose
    // sub_496C20 value is 0 .. 8.
    BOOL IsVisibleEquip();                                  // 0x490390
    // sub_4903F0 (index in ecx, pwID in eax, pdwValue in ebx; item, pwHigh pushed; CEnchant::vf11,
    // sub_4F2640): the parameter nIndex (ID, high WORD of its low DWORD, high DWORD) and its option
    // descriptor; NULL (outs untouched) for an index out of range.
    mfunc_desc* GetMagParamAt(int nIndex, WORD* pwID, WORD* pwHigh, DWORD* pdwValue); // 0x4903F0
    // sub_4904B0 (index in eax, item in ecx; CAlchemyMagicOptionOP::vf03, sub_496A70): the same
    // without the ID; the MLevel of the option goes to *pdwMLevel.
    // 0x4904B0
    mfunc_desc* GetMagParamDesc(int nIndex, WORD* pwHigh, DWORD* pdwValue, DWORD* pdwMLevel);
    // sub_490550 (pwID in edi; item, code, three out pointers pushed): the index of the first magic
    // parameter whose option has the parameter code; its ID, the high WORD of its low DWORD, its
    // high DWORD and its descriptor (ppDesc may be NULL) go out. -1 (outs 0) without one.
    // 0x490550
    int FindMagParam(DWORD dwCode, WORD* pwHigh, DWORD* pdwValue, mfunc_desc** ppDesc, WORD* pwID);
    // sub_490680 (__stdcall; sub_506B60): the level 3 entry of the magic option with the code name.
    static RefMagicOptLevel* FindMagicOptLevel3(const std::string& strName); // 0x490680
    // sub_490720 (__stdcall; the bless / enchant operations): appends a parameter to an equipment
    // that has room (CGItem::GetMagParamCapacity).
    BOOL AddMagParam(DWORD dwLow, DWORD dwHigh);            // 0x490720
    // sub_4907D0 (index in eax, item in ecx): replaces the parameter nIndex of an equipment.
    BOOL SetMagParam(int nIndex, DWORD dwLow, DWORD dwHigh); // 0x4907D0
    // sub_490830 (index in eax, item pushed): removes the parameter nIndex, the later ones move up.
    BOOL RemoveMagParam(int nIndex);                        // 0x490830
    // sub_490930 (player in eax, item in ecx; sub_4C8D10, sub_525DC0, sub_617F70): the creator of
    // the item is the player (its nick name for a specialty).
    BOOL IsCreatedBy(CGObjChar* pPC);                       // 0x490930
    // sub_4909F0 (item in ecx; kind, string pushed): the text of the item into the string (cleared
    // first; kinds 8 and 12 here).
    void GetText(BYTE byKind, std::string* pstrText);       // 0x4909F0
    // sub_491780 (__stdcall): the number of parameters an equipment may have (MaxMagicOptCount, plus
    // one per 'dura' / 'nrep' parameter, at most 12); 0 for no equipment.
    BYTE GetMagParamCapacity();                             // 0x491780
    // sub_491890 (__thiscall; CGItemExpendable::vf309, sub_4C7AF0): one use of the repair count
    // ('rep' above 1) of the item, saved at once and sent to the owner.
    void UseRepairCount();                                  // 0x491890
    // sub_4919E0 (__stdcall; CGItemEquip::vf317, CGObjCOS_Pet::vf400, ...): the character meets the
    // ReqLevel entries of the item (1: level, 0x201 .. 0x206: mastery level, 0x301: +0x1C58 of a
    // player, 2 .. 4 / 16 not checked). *pwError: 2, 0x18F7 or 0x186C.
    BOOL CheckReqLevel(CGObjChar* pChar, WORD* pwError);    // 0x4919E0
    // sub_491BD0 (string in ecx, item pushed): appends the text of the item to the string.
    void AppendText(std::string* pstrText);                 // 0x491BD0
    void TakeBindingOptions(CInstanceItem::BindingOptionList* pList); // 0x492480
    // sub_492560 (item in esi, index in bl; the socket stone operations): the binding option of type
    // 1 in the slot; NULL is logged ("CGItem::GetBindOption").
    CInstanceBindingOptionWithItem* GetBindOption(BYTE bySlot); // 0x492560
    // sub_4925C0 (item in edx, type in cl, option in eax): CInstanceItem::AddBindingOption.
    void AddBindingOption(BYTE byType, CInstanceBindingOptionWithItem* pOption); // 0x4925C0
    // sub_4925D0 (item in eax): +8 of the binding option 1 of the record, 0 without one.
    DWORD GetBindingOption1();                              // 0x4925D0
    // sub_4925F0 (item in eax, slot pushed): 0 without a socket in the slot, 1 for an empty one, 2
    // for one with an option.
    BYTE GetSocketState(BYTE bySlot);                       // 0x4925F0
    // sub_492680 (item in eax): sub_845BA0 on the record.
    int GetRentState();                                     // 0x492680
    // sub_492690 (item in eax): the rent type of the record's rent info, 0 without one.
    int GetRentType();                                      // 0x492690
    // sub_4926B0 (item in eax, other pushed): the two items have the same rent (sub_845A60); FALSE
    // for a NULL item.
    BOOL IsSameRent(CGItem* pOther);                        // 0x4926B0
    // sub_4926D0 (item in eax, rent info in ecx; sub_4B7A50): the rent info becomes the record's when
    // it has none and the IDs match.
    BYTE AttachRentInfo(CInstanceRentItemInfo* pRentInfo);  // 0x4926D0
    // sub_496C20 (item in eax; CGItemEquip slot 317, sub_490390): the equipment slot of the item's
    // TypeID (-1 asserted for an unknown one).
    int GetEquipSlot();                                     // 0x496C20
    // sub_498610 (item in eax; the inventory, the open market, CGItemExpendable slot 309 ...): an
    // avatar item (TypeID 3-1-14) is usable until the end time in its Data; other items always.
    // sub_498610 (item in eax)
    BOOL IsAvatarPeriodValid();                             // 0x498610
    // sub_4991B0 (ID out in edi; CBless_AvatarItemWithNPC / CEnchant_EnchantAvatarItem slot 9): the
    // index of the magic parameter with the option code dwCode and the ID wID; its ID, high WORD and
    // value go out (0 and -1 without one).
    // 0x4991B0
    int FindMagParamByCode(WORD* pwID, DWORD dwCode, WORD wID, WORD* pwHigh, DWORD* pdwValue);
    // sub_49A090 (item in eax, count in esi; CGObjNPC::vf398): the setter of slot 315 without the
    // negative check; returns the count.
    int SetCount(int nCount);                               // 0x49A090
    // sub_4A3150 (item in ebx, other in esi; sub_526F20): the other item is an expendable (TypeID
    // 3-3) with the same Params[9] as the item, and the item has no rent type (sub_492690).
    BOOL IsMatchingExpendable(CGItem* pOther);              // 0x4A3150
    // sub_4A31C0 (item in eax): the storage inside the item (+0x190), NULL when it has none.
    CGStorage* GetLinkedStorage();                          // 0x4A31C0
    // sub_4A69B0 (name in esi, __stdcall item): the CreaterName column of the item record.
    void SetCreaterName(const char* pszName);               // 0x4A69B0
    // sub_4DD770 (index in eax, item in ecx; sub_4EDD20): Desc of Params[nIndex] of the reference
    // item (RefObjItem), NULL for an index from 20 on or an item without reference.
    static const char* GetRefParamDesc(int nIndex, CGObj* pItem); // 0x4DD770
    int GetKeepingFee();                                    // 0x523650
    int IsHandEquip();                                      // 0x523680
    int GetMaxContain();                                    // 0x5236C0
    void ClearRecordDirty(unsigned int nGroup);             // rewrite helper
    CGObjChar* GetOwner();                                  // rewrite helper
    CInstanceObj* GetRecordObj();                           // rewrite helper
    const RefObjItem* GetRefItem();                         // rewrite helper
    BOOL IsAlchemyStone();                                  // rewrite helper
    BOOL IsLinkedStorageItem();                             // rewrite helper
    BOOL IsTimeLimitItem(const RefObjItem* pRef, BYTE byFlag); // rewrite helper
    // rewrite helper
    void NotifyTimedJob(CGObjPC* pPC, DWORD dwOp, DWORD dwTag, BYTE byValue, DWORD_PTR dwID);
    // rewrite helper
    int RegisterTimedJob(CGObjPC* pPC, int nKind, DWORD dwRefID, DWORD dwEndTime, int nArg5,
                         int nArg6, int nArg7, int nArg8, int nArg9);

public:
    // Former free functions (R4b2, CGItem placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own.
    // sub_4E3760 (item in eax, owner pushed)
    void ApplyEquipToOwner(CGObj* pOwner);                  // rewrite helper
    BOOL Field14C();                                        // rewrite helper
    // sub_4925B0 (type in al, item in ecx): the binding options of the type
    // (CInstanceItem::FindBindingOptions of the record), NULL without one.
    CInstanceItem::BindingOptionList* FindBindingOptions(BYTE byType); // rewrite helper
    const std::string& GetDropper();                        // rewrite helper
    float GetMagAttackMax() const;                          // rewrite helper
    float GetMagAttackMin() const;                          // rewrite helper
    WORD GetMaxDurability();                                // rewrite helper
    float GetPhyAttackMax() const;                          // rewrite helper
    float GetPhyAttackMin() const;                          // rewrite helper
    __int64 GetSerial64();                                  // rewrite helper
    __int64 ReadID64();                                     // rewrite helper
    void SetPickOwner(DWORD dwJID);                         // rewrite helper
};

C_ASSERT(FIELD_OFFSET(CGItem, m_pOwner) == 0x14C);
C_ASSERT(FIELD_OFFSET(CGItem, m_fPickOwnerTime) == 0x158);
C_ASSERT(FIELD_OFFSET(CGItem, m_nID64) == 0x160);
C_ASSERT(FIELD_OFFSET(CGItem, m_strDropper) == 0x170);
C_ASSERT(FIELD_OFFSET(CGItem, m_byLifeState) == 0x18C);
C_ASSERT(sizeof(CGItem) == 0x190);

// The inline rewrite helpers of CGItem (R4b2; formerly GItem_* free functions of GameExtern.h /
// Transaction.h).

// +0x14C of an item: set while the item is still owned (asserted to be 0 on removal).
inline BOOL CGItem::Field14C()
{
    return m_pOwner != NULL;
}

// Item fields: two 64-bit values (+0x160 / +0x168) and a string (+0x170).
inline __int64 CGItem::ReadID64()
{
    return m_nID64;
}

inline __int64 CGItem::GetSerial64()
{
    return m_nSerial;
}

inline const std::string& CGItem::GetDropper()
{
    return m_strDropper;
}

// sub_4901B0 (item in eax, JID in ecx; CGObjChar::vf149, CGObjNPC::vf398 and the drops): only
// the player of the JID may pick the item up for the next 30 seconds (0: anybody, -1: nobody;
// CGObjChar::vf149 passes GetJID, CGObjChar::CanPickItem compares it with GetJID).
inline void CGItem::SetPickOwner(DWORD dwJID)
{
    m_dwPickOwnerJID = dwJID;
    m_fPickOwnerTime = 0.0f;
}

// Out-of-line helpers of the game item (CGItem) around its record (CInstanceItem at +0x34).
// The callers are the enchant / socket code, the COS pets and the storage jobs.

// ---------------------------------------------------------------------------------------------
// The magic parameters (MagParamNum / MagParam of the record) and the binding options

// sub_48F610 (out in esi, TypeID1 in al, TypeID4 in dx, TypeID3 in cl; bionic, TypeID2 pushed;
// sub_524CD0, sub_525950, sub_525AC0): the packed TypeID.
WORD* TypeID_Make(WORD* pwOut, BYTE byTypeID1, WORD wTypeID4, BYTE byTypeID3, BYTE byBionic,
                  BYTE byTypeID2);

// sub_492980 / sub_4929C0 (TypeID in eax): 3-3-13-15 and 3-3-13 (not bionic).
inline BOOL TypeID_Is3_3_13_15(const WORD* pwTypeID)
{
    WORD wTypeID = *pwTypeID;
    return !(wTypeID & 2) && (wTypeID & 0x1C) == 0xC && (wTypeID & 0x60) == 0x60 &&
           (wTypeID & 0x780) == 0x680 && (wTypeID & 0xF800) == 0x7800;
}
inline BOOL TypeID_Is3_3_13(const WORD* pwTypeID)
{
    WORD wTypeID = *pwTypeID;
    return !(wTypeID & 2) && (wTypeID & 0x1C) == 0xC && (wTypeID & 0x60) == 0x60 &&
           (wTypeID & 0x780) == 0x680;
}

// ---------------------------------------------------------------------------------------------
// Map.cpp (CMap::FitPlace); provided by GS157 (CInstanceItem), GS34 / GS35 (CGObjChar, CGObjPC)

// sub_845E50 / sub_8459B0: CInstanceItem::ReleaseBindingOptions / ReleaseRentInfo
// (ServerCommon\InstanceRecords.h, chunk 97).
// sub_845A60 / sub_8461A0 / sub_8460F0 / sub_845BA0: CInstanceItem::IsSameRent (chunk 112) /
// FindBindingOptions / FindBindingOption / CheckRentPeriod (ServerCommon\InstanceRecords.h);
// sub_8459E0 (record in eax, rent info in ecx).
// InstanceItem_AttachRentInfo: CInstanceItem::AttachRentInfo (0x8459E0, ServerCommon\ShardDB.cpp; LINKGAP pass 3).
// sub_9742D0 (record in ecx; group, string pushed) is CDBRecord::BuildUpdate (BSLib/DB/Database.h):
// the UPDATE statement of a dirty group (-1: all); 1 when one was built.
// sub_4B84F0 (CGStorage::FindItemSlot from a first slot): CGStorage::FindItemSlotFrom, GStorageOP.h.

// sub_59E750: CGCharSkillBlock::GetMasteryLevel (GObjChar.h).
// GS34: CGObjPC::GetField_0x1C58 (player in eax).
// GObjPC_GetField1C58: CGObjChar::GetHwanLevel (0x4AA5A0, IDA CGObjPC::GetField_0x1C58; LINKGAP pass 3).
// slot 350 (+0x578) of a character: the item in the inventory slot, NULL for an empty one.
// GObjChar_GetInventoryItem: CGObjChar::GetInventoryItem (slot 350).

// sub_47ED60 (TypeID in eax; sub_510980): an item (TypeID1 3, not bionic) with the cash bit
// (bit 0) set.
inline BOOL TypeID_IsCashItem(const WORD* pwTypeID)
{
    WORD wTypeID = *pwTypeID;
    return !(wTypeID & 2) && (wTypeID & 0x1C) == 0xC && (wTypeID & 1);
}
