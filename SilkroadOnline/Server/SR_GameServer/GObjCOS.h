#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GObjChar.h"
#include "SR_GameServer/GObjNPC.h"

class CByteStream;

class CMsg;

struct GOBJ_MOVE_INFO;

// GObjCOS.cpp: the COS (the objects a player owns: carts, pets, mercenaries, the captured and
// following monsters and the siege assaulters). CGObjCOS is the base of every COS class; the
// owner (a player) is at +0x1CD8. The pets derive from CGObjCOS_Pet (GObjCOS_Pet.h), the cart
// is CGObjCOS_Cart (GObjCOS_Cart.h); the summoned / mercenary / captured / follower / assaulter
// classes are in GObjCOS_Summoned.h .. GObjCOS_Assaulter.h.

// ---------------------------------------------------------------------------------------------
// CGObjCOS (vftable 0xAF0C1C, 403 slots; CBase part vftable_4 0xAF126C): runtime class 0xADEB04
// ("CGObjCOS", 0x1CE0 bytes, no factory, base CGObjNPC). Slot 214 is the thunk
// j_CGObjNPC::vf214 (0x4C10B0), slot 397 ReturnConst_1_5 (0x9856E0). New slots 400 .. 402.

class CGObjCOS : public CGObjNPC
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS)                  // CBase slot 0 (0x4D1850)

public:
    // CGObjCOS::ctor (0x4D1900)
    CGObjCOS();
    // sub_4D1960 (CBase slot 1 0x4D4800 -> sub_4D3D10, the deleting destructor)
    virtual ~CGObjCOS();

    // sub_4D19B0: the NPC reset and no owner.
    virtual void Reset();                                   // 0
    // 0x4D27C0: an item of TypeID 0x46C (trade goods) in the inventory.
    virtual int IHaveTradeItem();                           // 186
    // 0x4D2820: an item of TypeID 0x146C in the inventory.
    virtual int GetWorldLayerEventHandlers2();              // 188
    virtual void Update(float fElapsed);                    // 211 (0x4D2990)
    // 0x4D9520 (GObjCOS_Summoned.cpp): the NPC part, then the owner from the spawn data (+0x4C).
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212
    virtual void FreeToPool(CGObj** ppObj);                 // 213 (0x4D18A0)
    // 0x4D2C20: a cart may not leave a safe region for an unsafe one while its owner trades.
    virtual int CanChangeRegion(DWORD_PTR dwFrom, DWORD_PTR dwTo);  // 220
    virtual void SetID64(__int64 nID64);                    // 223 (0x4D1820)
    // sub_4DDCC0 (folded for every COS and CGObjPC::GetID64): the ID of the record (+0x20),
    // unsigned.
    virtual __int64 GetID64();                              // 224
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294 (0x4D1CD0)
    // 0x4D2A00 / 0x4D29A0 / 0x4D2A70 / 0x4D2B20: the move is passed on to the owner riding this.
    virtual void StopMove(float fAngle, int nArg2);         // 300
    virtual BOOL StartMove(const GOBJ_MOVE_INFO* pInfo);    // 301
    virtual void StopTurn(float fAngle);                    // 302
    virtual void SetSpeedMode(BYTE byMode);                 // 303 (0x4D2BF0)
    virtual int MoveBy(const Vector3* pStep);                 // 305
    virtual int DieDefault();                               // 306 GS45 (0x52A000)
    virtual int DieInSiege();                               // 307 GS45 (0x52D1B0)
    virtual void OnDeath(DWORD_PTR dwArg1);                     // 311 (0x4D2CD0)
    virtual void UpdateSpeed();                             // 314 (0x4D2AD0)
    // GS45 (0x52A1E0 / 0x52D400)
    virtual INT_PTR TakeDamageDefault(INT_PTR nArg1, int nArg2, int nArg3, int nArg4,
                                      INT_PTR nArg5);  // 317
    // 318
    virtual int TakeDamageInSiege(INT_PTR nArg1, int nArg2, int nArg3, int nArg4, INT_PTR nArg5);
    virtual void BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID); // 320 (0x4D2010)
    // 0x4D2880 / 0x4D28B0 / 0x4D28E0: the side job tests of the owner (asserted).
    virtual int IsTraderSideJob();                          // 337
    virtual int IsThiefSideJob();                           // 338
    virtual int IsJobEnemy(DWORD_PTR dwArg1);                   // 339
    // 0x4D1BD0: the inventory from the character data (CharData*).
    virtual int CreateInventory(DWORD_PTR dwArg1);              // 349
    virtual int IsEnemyDefault(DWORD_PTR dwArg1);               // 356 GS45 (0x529AE0)
    virtual int IsEnemyInSiege(DWORD_PTR dwArg1);               // 357 GS45 (0x52CAD0)
    virtual int OnTownGuardCreated();                       // 391 (0x4D19D0)
    // 394 GS45 (0x528F40)
    virtual int CheckAttackableDefault(INT_PTR nArg1, int nArg2, INT_PTR nArg3);
    // 395 GS45 (0x52BDC0)
    virtual int CheckAttackableInSiege(INT_PTR nArg1, int nArg2, INT_PTR nArg3);
    // ReturnConst_1_5 (0x9856E0): every item of the inventory may drop.
    virtual BOOL CanDropItem(CGObjChar* pKiller, CGItem* pItem) { return 1; } // 397
    // 0x4D1FD0: 1 for anything but a cart; the items of a cart go offline, then the NPC drop.
    virtual int DropItems(CGObjChar* pKiller);              // 398
    // New slots
    // sub_825E50: asserted (the pets use an item, CGObjCOS_Pet::vf400).
    virtual void UseItem(CMsg* pMsg);                       // 400
    // 0x4D2050: the command source follows the owner (event 11); without either it is
    // asserted and dies (the result of the event / of slot 124).
    virtual int FollowOwner();                              // 401
    // 0x4D1EA0: the owner's job state (bit 0), murder state (bit 1) and trijob value (bit 2,
    // dropped here) to the region (0x30CA), for a cart or a gold pet.
    virtual void SendOwnerState(BYTE byMask);               // 402

    // Non-virtual helpers of GObjCOS.cpp
    // sub_4D1A50 (__stdcall; slot 349, sub_4FC960): the usable inventory size for the owner's
    // level (CLAMP to 1 .. the inventory size of the reference, line 166).
    int CalcInventorySize(BYTE byOwnerLevel);
    // sub_4D1C90 (COS in esi): the owner's name (the character name while the owner is a thief,
    // else the nickname); "Unknown" without one.
    const char* GetOwnerName();
    // sub_4D20C0 (COS in eax; sub_4FA1F0, sub_4FBDD0, sub_4FDA80, sub_4FDB00): the COS leaves
    // its owner (event 12) and dies.
    void DetachFromOwner();
    // sub_4D2140 (COS in edi): 0x30C9 kind 1 (the COS is gone) to the owner.
    void SendRemovedToOwner();
    // sub_4D21A0 (COS in esi; sub_4EC640): the command source stops (event 9), the speed mode
    // of the owner.
    void FollowOwnerSpeedMode();
    // sub_4D21E0 (COS in eax; sub_4FC6D0): event 10 of the command source.
    void NotifyCmdSource10();
    // sub_4D2200 (message in eax, COS pushed; sub_4FC400): a command of the owner for the COS
    // (move, attack, stop, pick up, use an item ...).
    WORD OnOwnerCommand(CMsg* pMsg);
    // sub_4D2910 (__thiscall; CGPackageItem::vf03, sub_60C1F0, sub_617000, sub_617A50): the price
    // of every item of the inventory times its count.
    __int64 GetInventoryValue();
    // sub_4D2D20 (COS in eax; sub_60C1F0): the count of the speciality goods in the inventory.
    int CountSpecialtyGoods();

    CGObjChar* GetOwner()
    {
        return m_pOwner;
    }

    static CChunkAllocatorST<CGObjCOS> s_Pool;              // 0xCD3720

public:
    CGObjChar*          m_pOwner;           // +1CD8 the owner (a player)
    DWORD               m_dw1CDC;           // +1CDC

public:
    // Former free functions (R4b, CGObjCOS placeholders): the address of each body,
    // "rewrite helper" where the original has no function of its own. The static ones
    // take no CGObjCOS.
    // sub_4D2DA0 (rarity in edi; sub_4D1A50, sub_60C1F0, sub_60C360): the size factor of a COS
    // rarity (1: 40, 2: 30); another value is logged and asserted and gives 0.
    static WORD GetRarityFactor(const WORD* pwRarity);      // 0x4D2DA0
    // sub_4D4B80 (pet in eax; GObjCOS_Pet.cpp): the HGP of the pet record (+0x34, WORD +0x68).
    static WORD GetHGP(CGObj* pObj);                        // 0x4D4B80
};

C_ASSERT(FIELD_OFFSET(CGObjCOS, m_pOwner) == 0x1CD8);

C_ASSERT(sizeof(CGObjCOS) == 0x1CE0);

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjCOS.cpp calls.

// GS35 .. GS36 (CGObjPC): the slots of the owner beyond CGObjChar's and its ride (+0x1D18,
// CGObjPC_COSManager::GetRide).
// sub_60C330 (GS80; player in ecx): the trijob value of slot 402 bit 2.
// GObjPC_GetTrijobValue: CGObjPC::GetTradeScaleLevel (sub_60C330, TrijobMgr.h; LINKGAP pass 3).
// GS62 / GS63: sub_5A0240 / sub_5A16C0 are CGCharSkillBlock::RemoveOwnerBuffs /
// EndBuffsByFlags (GCharSkillBlock.h).

// GObjCOS_Cart.cpp: the cart of a trader (TypeID 1-2-3, the factory's second COS pool).

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Cart (vftable 0xAF127C, 403 slots; CBase part vftable_4 0xAF18CC): runtime class
// 0xADEB18 ("CGObjCOS_Cart", 0x1CE0 bytes, no factory, base CGObjCOS). Only slots 0, 213 and 214
// differ from CGObjCOS.

class CGObjCOS_Cart : public CGObjCOS
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_Cart)             // CBase slot 0 (0x4D2DE0)

public:
    // CGObjCOS_Cart::ctor (0x4D2E90)
    CGObjCOS_Cart();
    // sub_4D2EF0 (CBase slot 1 0x4D47F0 -> sub_4D3D70, the deleting destructor)
    virtual ~CGObjCOS_Cart();

    // sub_4D95C0 (folded with CGObjCOS_Summoned::Reset): jumps to CGObjCOS::Reset (sub_4D19B0).
    virtual void Reset();                                   // 0
    virtual void FreeToPool(CGObj** ppObj);                 // 213 (0x4D2E30)
    // j_j_CGObjNPC::vf214 (0x4D2F40, folded with CGObjCOS_Summoned's slot 214): CGObjCOS's.
    virtual void Release();                                 // 214

    static CChunkAllocatorST<CGObjCOS_Cart> s_Pool;         // 0xCD3780
};

C_ASSERT(sizeof(CGObjCOS_Cart) == 0x1CE0);
