#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/GObjCOS.h"
#include "SR_GameServer/TimedJobManagerForPet.h"

struct STORAGE_UPDATE;

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Pet (vftable 0xAF1A4C, 403 slots; CBase part vftable_4 0xAF209C): runtime class
// 0xADEAC0 ("CGObjCOS_Pet", 0x1E08 bytes, no factory, base CGObjCOS). There is no pool of this
// class: the factory makes gold pets and silk pets. Slot 227 is nullsub_2, slot 311 nullsub_4,
// slot 402 nullsub_4.

class CGObjCOS_Pet : public CGObjCOS
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_Pet)              // CBase slot 0 (0x4D48B0)

public:
    // CGObjCOS_Pet::ctor (0x4D48E0, __stdcall)
    CGObjCOS_Pet();
    // sub_4D4970 (CBase slot 1 0x4D9430, the deleting destructor)
    virtual ~CGObjCOS_Pet();

    // sub_4D49E0: the COS reset and no level data.
    virtual void Reset();                                   // 0
    // 0x4D4A50: the JID of the owner (asserted).
    virtual DWORD GetJID();                                 // 2
    // 0x4D4820: the name of the record.
    virtual const char* GetCharName();                      // 59
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212 (0x4D4B10)
    virtual void Release();                                 // 214 (0x4D4A00)
    virtual void WriteAvailableInteractions(DWORD_PTR dwArg1, CMsg* pMsg) {} // 227 (nullsub_2)
    virtual void WriteToStream(CByteStream* pStream, int nMode); // 294 (0x4D4B90)
    virtual int DieDefault();                               // 306 GS45 (0x529F70)
    virtual int DieInSiege();                               // 307 GS45 (0x52D120)
    virtual void OnDeath(DWORD_PTR dwArg1) {}                   // 311 (nullsub_4)
    virtual void BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID); // 320 (0x4D4A70)
    virtual void OnTick1s();                                // 364 (0x4D4A30)
    virtual void OnAsyncQueryResult(DWORD_PTR dwArg1, DWORD dwArg2); // 373 (0x4D4AB0)
    // 0x4D4810: the timed job manager of the pet (the CTimedJobManager of OpenMarket.h).
    virtual CTimedJobManager* vf374();                      // 374
    // 0x4D4F60: the pick-up of an item (operation 0x11 of the storage update in the message).
    virtual void StorageOperation(DWORD_PTR dwArg1);            // 386
    // 0x4D4EE0: an item the pet may pick up (1), a speciality good (0x18B1) or the check result.
    virtual WORD CheckPickItem(DWORD dwArg1);               // 387
    virtual int OnTownGuardCreated();                       // 391 (0x4D4A20)
    // 0x4D57B0: an item of the owner's inventory used for the pet.
    virtual void UseItem(CMsg* pMsg);                       // 400
    virtual void SendOwnerState(BYTE byMask) {}             // 402 (nullsub_4)

    // sub_4D5510 (item in eax; pet, update pushed): who gets a picked item: the owner, or a
    // party member in range when the party shares the items (or a pet of that member).
    WORD SelectPickReceiver(CGItem* pItem, STORAGE_UPDATE* pUpdate);

public:
    const BYTE*             m_pLevelData;       // +1CE0 the level data of the gold pet's level
    CTimedJobManagerForPet  m_TimedJobMgr;      // +1CE4
};

C_ASSERT(FIELD_OFFSET(CGObjCOS_Pet, m_pLevelData) == 0x1CE0);

C_ASSERT(FIELD_OFFSET(CGObjCOS_Pet, m_TimedJobMgr) == 0x1CE4);

C_ASSERT(sizeof(CGObjCOS_Pet) == 0x1E08);

// GObjCOS_GoldPet.cpp: the attack pet (TypeID 1-2-3, the factory's third COS pool): its hunger
// (HGP), its experience and level (it grows into the next reference object), its death and
// the experience of its attackers.

// ---------------------------------------------------------------------------------------------
// CGObjCOS_GoldPet (vftable 0xAF20AC, 403 slots; CBase part vftable_4 0xAF26FC): runtime class
// 0xADEAD4 ("CGObjCOS_GoldPet", 0x1E10 bytes, no factory, base CGObjCOS_Pet). Slot 349 is
// ReturnConst_1_4.

class CGObjCOS_GoldPet : public CGObjCOS_Pet
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_GoldPet)          // CBase slot 0 (0x4D48C0)

public:
    // CGObjCOS_GoldPet::ctor (0x4D5C20)
    CGObjCOS_GoldPet();
    // sub_4D5C80 (CBase slot 1 0x4D9420, the deleting destructor)
    virtual ~CGObjCOS_GoldPet();

    // sub_4D5CD0: the pet reset and no hunger.
    virtual void Reset();                                   // 0
    // 0x4D6370: the experience of the pet (nExp / nSkillExp as two DWORDs each).
    virtual BOOL OffsetExpPoint(int nArg1, DWORD_PTR dwValue, int nArg3, int nArg4, int nArg5,
                                INT_PTR nArg6);                 // 92
    // 0x4D5E00: the hunger grows by the seconds; the HGP drops by whole points.
    virtual void Update(float fElapsed);                    // 211
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212 (0x4D5CF0)
    virtual void FreeToPool(CGObj** ppObj);                 // 213 (0x4D5BC0)
    // j_CGObjCOS_Pet::vf214 (0x4D6F30, folded with CGObjCOS_SilkPet's slot 214).
    virtual void Release();                                 // 214
    // 0x4D5D50: the level data; a hungry pet (below 30 %) gets the hunger penalty.
    virtual void PostInitialize();                          // 215
    // 0x4D6190: HP, HGP and the abnormal states (bit 1 cleared).
    virtual void WriteVitalInfo(BYTE byMode, CMsg* pMsg);   // 310
    // 0x4D6870: a dead pet loses experience to its killer.
    virtual void OnDeath(DWORD_PTR dwArg1);                     // 311
    // 0x4D6180: jumps to CGObjCOS_Pet::BackupDB.
    virtual void BackupDB(INT_PTR nArg1, int nArg2, DWORD dwGameID); // 320
    virtual int CreateInventory(DWORD_PTR dwArg1) { return 1; } // 349 (ReturnConst_1_4)
    // 0x4D68C0: the experience of the attackers (a party shares its part); the attacker with
    // the most damage.
    virtual CGObjChar* DistributeExp(DWORD_PTR dwArg1);         // 399
    // 0x4D6DB0: CGObjCOS::SendOwnerState without bit 2.
    virtual void SendOwnerState(BYTE byMask);               // 402

    // sub_4D60A0 (pet in eax): the eight parameters of a hungry pet (mode 3, 50).
    void ApplyHungerPenalty();
    // sub_4D6210 (__stdcall): the level of the record; the pet becomes the reference object the
    // levels lead to (the owner mutates it), 0x3054 to the region, the relations (8).
    void LevelUp(BYTE byOldLevel, BYTE byNewLevel);
    // sub_4D6C80 (killer in ebx, pet in esi): the experience lost to a killer (a murderer's pet
    // and a monster take more).
    void LoseExpOnDeath(CGObjChar* pKiller);

    static CChunkAllocatorST<CGObjCOS_GoldPet> s_Pool;      // 0xCD37E0

public:
    float               m_fHungerLoss;      // +1E08 the HGP not taken yet
    DWORD               m_dw1E0C;           // +1E0C
};

C_ASSERT(FIELD_OFFSET(CGObjCOS_GoldPet, m_fHungerLoss) == 0x1E08);

C_ASSERT(sizeof(CGObjCOS_GoldPet) == 0x1E10);

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what GObjCOS_GoldPet.cpp calls.

// GObjCOS_SilkPet.cpp: the pick-up pet of the item mall (TypeID 1-2-3, the factory's fourth COS
// pool): a fixed inventory of 28 slots and a rent end.

// ---------------------------------------------------------------------------------------------
// CGObjCOS_SilkPet (vftable 0xAF270C, 403 slots; CBase part vftable_4 0xAF2D5C): runtime class
// 0xADEAE8 ("CGObjCOS_SilkPet", 0x1E08 bytes, no factory, base CGObjCOS_Pet).

class CGObjCOS_SilkPet : public CGObjCOS_Pet
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_SilkPet)          // CBase slot 0 (0x4D48D0)

public:
    // CGObjCOS_SilkPet::ctor (0x4D6E70)
    CGObjCOS_SilkPet();
    // sub_4D6ED0 (CBase slot 1 0x4D9410, the deleting destructor)
    virtual ~CGObjCOS_SilkPet();

    // sub_4D6F20: jumps to CGObjCOS_Pet::Reset.
    virtual void Reset();                                   // 0
    // 0x4D6FE0: CGObjCOS::Update.
    virtual void Update(float fElapsed);                    // 211
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);    // 212 (0x4D6F40)
    virtual void FreeToPool(CGObj** ppObj);                 // 213 (0x4D6E10)
    // j_CGObjCOS_Pet::vf214 (0x4D6F30, folded with CGObjCOS_GoldPet's slot 214).
    virtual void Release();                                 // 214
    // 0x4D6F70: 28 usable slots of the reference inventory size.
    virtual int CreateInventory(DWORD_PTR dwArg1);              // 349
    // 0x4D6FF0: the rent of the pet ends: logged (0xD5) and despawned.
    virtual void OnTick30s();                               // 368

    static CChunkAllocatorST<CGObjCOS_SilkPet> s_Pool;      // 0xCD3840
};

C_ASSERT(sizeof(CGObjCOS_SilkPet) == 0x1E08);

class CByteStream;

// GObjCOS_Summoned.cpp: CGObjCOS_Summoned, the base of the summoned COS (mercenary, captured
// monster, follower, assaulter), and CGObjCOS::Initialize (0x4D9520, between the COS classes;
// the class is in GObjCOS.h).

// The pool of a summoned COS class and its slot 213 (the four classes differ only by name):
// s_Pool (500 objects, named after the class), FreeToPool and the factory getter.
#define GOBJCOS_DECLARE_POOL(class_name)                                                        \
    public:                                                                                     \
        virtual void FreeToPool(CGObj** ppObj);         /* 213 */                               \
        static CChunkAllocatorST<class_name> s_Pool;

#define GOBJCOS_IMPLEMENT_POOL(class_name, getter_name)                                         \
    CChunkAllocatorST<class_name> class_name::s_Pool(NULL, 0, 500, #class_name);                \
    void class_name::FreeToPool(CGObj** ppObj)                                                  \
    {                                                                                           \
        GObjPool_Delete(s_Pool, ppObj, #class_name);                                            \
    }                                                                                           \
    CGObj* getter_name()                                                                        \
    {                                                                                           \
        return GObjPool_New(class_name::s_Pool);                                                \
    }

// ---------------------------------------------------------------------------------------------
// CGObjCOS_Summoned (403 slots; runtime class 0xADE9CC "CGObjCOS_Summoned", base CGObjCOS, no
// pool of its own): slots 294 and 368 are pure.

class CGObjCOS_Summoned : public CGObjCOS
{
    BS_DECLARE_RUNTIME_CLASS(CGObjCOS_Summoned)         // CBase slot 0 (0x4D9440)

public:
    // CGObjCOS_Summoned::ctor (0x4D9450, __stdcall)
    CGObjCOS_Summoned();
    // sub_4D94D0 (the deleting destructor CGObjCOS_Summoned::vf01 0x4DD550)
    virtual ~CGObjCOS_Summoned();

    // sub_4D95C0 (also CGObjCOS_Mercenary / _Cart slot 0): CGObjCOS::Reset.
    virtual void Reset();                                   // 0
    // j_j_CGObjNPC::vf214 (0x4D2F40, shared with CGObjCOS_Cart): CGObjCOS::Release.
    virtual void Release();                                 // 214
    virtual void WriteToStream(CByteStream* pStream, int nMode) = 0; // 294
    virtual int DieDefault();                               // 306 GS45 (0x529F10)
    virtual int DieInSiege();                               // 307 GS45 (0x52D0C0)
    virtual void OnTick30s() = 0;                           // 368
    // CGObjCOS_Summoned::vf401 (0x4D95D0, also Mercenary / Assaulter): event 11 {2, owner game
    // ID} to the command source; without source or owner asserted and the life state 3.
    virtual int FollowOwner();                              // 401

protected:
    // sub_4DA140 (slot 294 of CGObjCOS_Follower / _Assaulter): mode 1 the game ID, the record
    // (mode 1) and the inventory, else CGObjNPC's; then the game ID of the owner (0 without).
    void WriteToStreamWithOwner(CByteStream* pStream, int nMode);
    // The mode 1 part of every summoned slot 294.
    void WriteRecordAndInventory(CByteStream* pStream);
    // sub_4DA380 (slot 306 of CGObjCOS_Follower / _Assaulter): event 0x19 of the owner (slot 81,
    // asserted without owner), then CGObjChar::Despawn.
    int DieAndNotifyOwner();
    // Event 11 {dwKind, owner game ID} to the command source (slot 401 of the classes).
    int SendOwnerEvent(DWORD dwKind);
};

C_ASSERT(sizeof(CGObjCOS_Summoned) == 0x1CE0);

// ---------------------------------------------------------------------------------------------
// Provided by later parts: what the summoned COS classes call.

class CMsg;

struct STORAGE_UPDATE;
