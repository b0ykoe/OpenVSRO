#pragma once

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/TimedJob.h"

// ---------------------------------------------------------------------------------------------
// CTJ_EnterWorldGroupKeeper (vftable 0xB05274, 15 slots, 0x14 bytes; ctor 0x650840, dtor
// 0x6508A0; pool 0xD15DB8): the cool time of a game world group; the job ends at TimeToKeep (an
// absolute time).

class CTJ_EnterWorldGroupKeeper : public CTimedJob
{
public:
    // CTJ_EnterWorldGroupKeeper::ctor (0x650840)
    CTJ_EnterWorldGroupKeeper();
    // sub_6508A0 (the eh vector destructor of the pool): CTimedJob's destructor only.
    virtual ~CTJ_EnterWorldGroupKeeper();                                   // 0

    // CTJ_EnterWorldGroupKeeper::vf03 (0x6557A0): CTimedJob's slot 3 (with 0); with bNew 1 the
    // record's TimeToKeep (seconds) becomes now plus that span. 1, or the base's 0.
    virtual int Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner, ITimedJobCommonData* pRecord,
                           int bNew);                                       // 3
    // CTJ_EnterWorldGroupKeeper::vf08 (0x6558E0): every 10 seconds of the tick the end time is
    // checked; 0 once it is reached.
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_EnterWorldGroupKeeper::vf10 (0x655760): slot 9, then back to
    // g_TJEnterWorldGroupKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_EnterWorldGroupKeeper::vf12 (0x655820): 0x320C {12, job ID, the seconds to the end}
    // through the manager (nothing sent without a message). TRUE.
    virtual INT_PTR Start();                                                   // 12
};

C_ASSERT(sizeof(CTJ_EnterWorldGroupKeeper) == 0x14);

// The pool of the world group keepers (0xD15DB8). Provided by the chunk of its initializer.
extern CChunkAllocatorST<CTJ_EnterWorldGroupKeeper> g_TJEnterWorldGroupKeeperPool;
