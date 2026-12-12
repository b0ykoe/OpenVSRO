#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/CoolTime.h"
#include "SR_GameServer/TimedJob.h"

// ---------------------------------------------------------------------------------------------
// CTJ_CoolTimeKeeper (vftable 0xB05004, 16 slots, 0x14 bytes; ctor 0x650310, dtor sub_650370;
// pool 0xD15C38, category 6): the long cool times of a player (5 minutes and more) kept in a
// timed job record of job ID 100 (items) or 200 (skills); PC_BLOCK_1F40 owns the running
// entries. Start restores them from the record; the job lives while the record keeps a slot.

class CTJ_CoolTimeKeeper : public CTimedJob
{
public:
    // CTJ_CoolTimeKeeper::ctor (0x650310): the vftable only.
    CTJ_CoolTimeKeeper();
    // sub_650370 (the eh vector destructor of the pool): CTimedJob's destructor only.
    virtual ~CTJ_CoolTimeKeeper();                                          // 0

    // CTJ_CoolTimeKeeper::vf08 (0x653840): nonzero while the record's TimeToKeep (the used
    // slots) is not 0.
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_CoolTimeKeeper::vf10 (0x6537E0): slot 9, then back to g_TJCoolTimeKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_CoolTimeKeeper::vf12 (0x653820): the cool times of the record into the owner's cool
    // time block (PC_BLOCK_1F40::RestoreFromRecord), its result.
    virtual INT_PTR Start();                                                   // 12
    // CTJ_CoolTimeKeeper::vf15 (0x653860): the cool time block of the owner (CGObjPC +0x1F40);
    // NULL (asserted) for an owner that is no player.
    virtual PC_BLOCK_1F40* GetCoolTimeBlock();                              // 15
};

C_ASSERT(sizeof(CTJ_CoolTimeKeeper) == 0x14);

// The pool of the cool time keepers (0xD15C38; the dynamic initializer 0x657B40 passes no init
// function, 500 items per block and the name "CTJ_CoolTimeKeeper"; defined in
// TJ_CoolTimeKeeper.cpp; CTimedJobManager::CreateJob reaches Alloc through the ICF thunk
// 0x6537D0, the AllocItemBlock / Free bodies 0x65B3C0 are the template's).
extern CChunkAllocatorST<CTJ_CoolTimeKeeper> g_TJCoolTimeKeeperPool;
