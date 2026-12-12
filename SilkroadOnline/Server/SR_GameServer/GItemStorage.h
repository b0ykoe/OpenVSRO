#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"
#include "BSLib/DB/Database.h"
#include "SR_GameServer/GObj.h"
#include "SR_GameServer/GStorage.h"
#include "SR_GameServer/GStorageOP.h"

// GItemStorage.cpp: the storage item (CGItemStorage, TypeID 3-2-3: an item that holds a storage
// of its own) and its pool, plus the storage helpers of the item part that lie next to it
// (CGItem::GetLinkedStorage of AQStorageUpdater.h, PCDATA_ITEM_ENTRY::Apply of CharData.h).

class CGItem;
class CGStorage;
class CGObjChar;
struct PCDATA_ITEM_ENTRY;

// ---------------------------------------------------------------------------------------------
// Provided by GS21: CGItemContainer (ctor 0x492A00, dtor sub_492A80, vftable 0xAE9934, 325
// slots), the base of the container items (COS summoner, monster capsule, storage). Its slot 0
// (0x49A990, GS23) and slot 214 (j_CGItem::vf214 0x49A9A0, GS23) are thunks to CGItem's.
#include "SR_GameServer/GItemCOSSummoner.h"

// ---------------------------------------------------------------------------------------------
// CGStorage (GS27, GStorage.h): the constructor sub_4B74E0, the destructor, Clear sub_4B75D0 and
// CGStorage::LoadItems sub_4B7680; sub_4B86F0 CGStorage::CountItemsHasSameRefObj (storage in esi,
// four arguments pushed; GS28, GStorageOP.h).

// ---------------------------------------------------------------------------------------------
// CGItemStorage (vftable 0xAEB824, 327 slots; CBase part vftable_4 0xAEBD44; 0x1B8 bytes): the
// container item with a CGStorage at +0x190. New slots 325 / 326.

class CGItemStorage : public CGItemContainer
{
public:
    // CGItemStorage::ctor (0x4A2E10)
    CGItemStorage();
    // sub_4A2E80 (CBase slot 1: vector deleting sub_4A38C0, thunk CGItemStorage::vf01 0x4A3E30)
    virtual ~CGItemStorage();

    // sub_4A2EF0: jumps to the container's slot 0 (0x49A990); the same function is slot 0 of
    // CGItemCOSSummoner and CGItemMonsterCapsule.
    virtual void Reset();                                                           // 0
    // CGItemStorage::vf212 (0x4A2F20): TRUE only when CGItem's returns exactly 1.
    virtual BOOL Initialize(DWORD dwWorldLayer, DWORD dwGameID, CInstanceObj* pRecord,
                            DWORD_PTR dwArg4, DWORD_PTR dwArg5);                            // 212
    // CGItemStorage::vf213 (0x4A2DB0): back to the pool.
    virtual void FreeToPool(CGObj** ppObj);                                         // 213
    // CGItemStorage::vf214 (0x4A2F00): the storage is emptied, then the container's slot 214.
    virtual void Release();                                                         // 214
    // CGItemStorage::vf294 (0x4A2F50): CGItem's, then in mode 1 the DWORD of slot 326.
    virtual void WriteToStream(CByteStream* pStream, int nMode);                    // 294
    // Slot 306 of the vftable is CGItem::vf306 (0x491750) again (pure in the container).
    virtual WORD DoJob(int* pnCount, CMsg* pMsg, DWORD_PTR dwArg3)                      // 306
    {
        return CGItem::DoJob(pnCount, pMsg, dwArg3);
    }
    // Slot 307: nullsub_7 (0x934DA0, retn 0Ch).
    virtual void UseSummonOrScroll(CMsg* /*pMsg*/, WORD* /*pwResult*/,
                                   DWORD_PTR /*dwArg3*/) {}                            // 307
    // CGItemStorage::vf325 (0x4A2F90): for the item's own ID64 the storage is loaded from an
    // empty item entry and the record's Data becomes 0xFF; FALSE for another ID or on failure.
    virtual BOOL LoadEmptyStorage(__int64 nID64);                                   // 325
    // CGItemStorage::vf326 (0x4A30B0): CountItemsHasSameRefObj(1, 0, 0, 0) of the storage,
    // -1 when it has no owner or no type.
    virtual int CountStoredItems();                                                 // 326

    CGStorage* GetStorage()
    {
        return &m_Storage;
    }

public:
    // +190 (0x24 bytes): constructed (sub_4B74E0) after the container and destroyed before it.
    CGStorage           m_Storage;
    DWORD               m_dw1B4;            // +1B4 not touched by this part
};

C_ASSERT(FIELD_OFFSET(CGItemStorage, m_Storage) == 0x190);
C_ASSERT(FIELD_OFFSET(CGItemStorage, m_dw1B4) == 0x1B4);
C_ASSERT(sizeof(CGItemStorage) == 0x1B8);

// The pool of the storage items (0xCCF050; dynamic initializer sub_4A31E0, atexit sub_4A32B0).
extern CChunkAllocatorST<CGItemStorage> g_GItemStoragePool;

// sub_4A2D70 (GObjPool_New3_2_3, declared in GObjFactory.h): an object from the pool, Reset,
// marked in use.


// sub_492690 (CGItem::GetRentType) and the owner +0x14C (CGItem::m_pOwner): GItem.h.
