#pragma once

#include <winsock2.h>
#include <windows.h>
#include <vector>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/InstanceCOS.h"
#include "SR_GameServer/GItem.h"                // CGItem
#include "SR_GameServer/AsyncQuery_SkillManager.h"

// GItemContainer.cpp: the container items (CGItemContainer: COS summoners, monster capsules,
// storages) and the parts of the COS summoner (CGItemCOSSummoner, GItemCOSSummoner.h) in GS21's
// range.

// ---------------------------------------------------------------------------------------------
// CGItemContainer (vftable 0xAE9934, 325 slots; CBase 0xAE9E4C; 0x190 bytes; ctor 0x492A00,
// dtor sub_492A80)

class CGItemContainer : public CGItem
{
public:
    // CGItemContainer::ctor (0x492A00)
    CGItemContainer();
    // sub_492A80
    virtual ~CGItemContainer();

    // 0x49A990 (folded with CGItemExpendable, GS23's range): CGItem::Reset.
    virtual void Reset();                                                   // 0
    // CGItemContainer::vf212 (0x492AD0): CGItem::Initialize as 0 / 1.
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);                    // 212
    // 0x49A9A0 (folded with CGItemExpendable, GS23's range): CGItem::Release.
    virtual void Release();                                                 // 214
    // CGItemContainer::vf216 (0x492B10): the clone has Data 0 and no dirty groups.
    virtual CGObj* CloneItem(const DWORD* pdwPlace);                        // 216
    virtual void WriteToStream(CByteStream* pStream, int nMode) = 0;        // 294
    virtual int HasMagParam() { return 0; }                                 // 300 0x559C70
    // 0x49A140 (folded, GS23's range): *pwError = 3, 0.
    virtual int CheckUnequip(WORD* pwError);                                // 301
    virtual int CheckEquip(WORD* pwError);                                  // 302
    virtual WORD DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR dwArg3) = 0;         // 306
    virtual void UseSummonOrScroll(CMsg* pMsg, WORD* pwResult, DWORD_PTR dwArg3) = 0; // 307
    virtual int GetStockCount() { return 1; }                               // 314 0x5ECFD0
    virtual int SetStockCount(int nArg1) { return 1; }                      // 315 0x677A00
    // CGItemContainer::vf321 (0x492B00, a jump to CGItem::vf321)
    virtual void SetOwner(CGObj* pOwner);                                   // 321
};

C_ASSERT(sizeof(CGItemContainer) == 0x190);

class CInstanceCOS;

struct RefObjCommon;

// The item that summons a COS (RTTI CGItemCOSSummoner, vftable 0xAE9E5C, 329 slots, 0x200 bytes;
// TypeID 3-2-1, pool getter sub_492B70): the summoned COS is the character data at +0x190 (its
// record is the CInstanceCOS whose ID the item record keeps in Data).
class CGItemCOSSummoner : public CGItemContainer
{
public:
    // CGItemCOSSummoner::ctor (0x492C10), sub_492C80 (deleting 0x495670 through the vector
    // deleting destructor sub_494B80); GItemContainer.cpp.
    CGItemCOSSummoner();
    virtual ~CGItemCOSSummoner();

    // sub_4A2EF0 (GItemStorage.cpp; shared with CGItemStorage and CGItemMonsterCapsule).
    virtual void Reset();                                                   // 0
    // CGItemCOSSummoner::vf213 (0x492BB0, GItemContainer.cpp): back to s_Pool.
    virtual void FreeToPool(CGObj** ppObj);                                 // 213
    // CGItemCOSSummoner::vf214 (0x492CF0, GItemContainer.cpp): a character data that is not
    // empty is released, then CGItemContainer's slot.
    virtual void Release();                                                 // 214
    // 0x492D40
    virtual void WriteToStream(CByteStream* pStream, int nMode);            // 294
    // CGItemCOSSummoner::vf303 (0x4929F0)
    virtual CharData* GetCharData() { return &m_CharData; }                 // 303
    // 0x493790
    virtual void RefreshEngagedCOS(std::vector<CharData>* pvecData);        // 304
    // 0x4939F0
    virtual void ReleaseCharData();                                         // 305
    // 0x493070
    virtual WORD DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR nArg3);              // 306
    // 0x493100
    virtual void UseSummonOrScroll(CMsg* pMsg, WORD* pwResult, DWORD_PTR nArg3); // 307
    // 0x493960
    virtual int SendStateToOwner();                                         // 325
    // 0x493440
    virtual void SetEngagedCOS(CInstanceCOS* pCOS);                         // 326
    // 0x493590
    virtual void SetEngagedCOSforOpenMarket(CInstanceCOS* pCOS);            // 327
    // CGItemCOSSummoner::vf328 (0x492D20, GItemContainer.cpp): the state byte the client gets
    // for the COS state bits: 4 without bit 0, 2 with bits 0 and 1, otherwise 3.
    virtual BYTE GetSummonState(BYTE byState);                              // 328

    // sub_493650 (item in eax; sub_4FB490): takes the lists of pData (the data is cleared).
    void TakeCharData(CharData* pData);

public:
    CharData        m_CharData;     // +190 the summoned COS (m_pRecord: CInstanceCOS)
    DWORD           m_dw1FC;        // +1FC

    // 0xCCEED0 (dynamic initializer: CChunkAllocatorST ctor sub_493DC0, exit function
    // sub_493E90; Free sub_493F50, PopFree sub_494260, AllocItemBlock sub_494580).
    static CChunkAllocatorST<CGItemCOSSummoner> s_Pool;
};

C_ASSERT(FIELD_OFFSET(CGItemCOSSummoner, m_CharData) == 0x190);

C_ASSERT(sizeof(CGItemCOSSummoner) == 0x200);

C_ASSERT(FIELD_OFFSET(CChunkAllocatorST<CGItemCOSSummoner>, m_FreeQue) == 0x10);

// ---------------------------------------------------------------------------------------------
// Provided by the player parts (CGObjPC, GS35 and later)

// sub_4B84F0 (CGStorage::FindItemSlotFrom): GStorageOP.h; sub_4EFA00 (CGObjPC::SendItemChange):
// GItem.h.

// slot 360 (+0x5A0)
// GObjPC_IsCasting: CGObjChar::IsCasting (slot 360).

