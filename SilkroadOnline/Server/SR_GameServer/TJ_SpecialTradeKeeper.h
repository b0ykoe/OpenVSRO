#pragma once

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/TimedJob.h"

// CTJ_SpecialTradeKeeper (vftable 0xB0509C, 0x14 bytes; ctor 0x650470; pool 0xD15B18,
// category 7): the special trade time of a player. Job ID 0 lasts 36500 days and a minute, job
// ID 1 ten minutes; any other job ID asserts. Chunk 67.
class CTJ_SpecialTradeKeeper : public CTimedJob
{
public:
    // CTJ_SpecialTradeKeeper::ctor (0x650470): CTimedJob's constructor, then the vftable.
    CTJ_SpecialTradeKeeper();
    // The destructor (sub_6504D0, a forwarder to CTimedJob's slot 9) is CTimedJob's.

    // CTJ_SpecialTradeKeeper::vf03 (0x6518C0): CTimedJob's slot 3 with 0; with nArg4 (BYTE) 1
    // the record's TimeToKeep becomes now plus the time of the job ID. 1, or 0 when the base
    // fails or for another job ID (asserted).
    virtual int Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner, ITimedJobCommonData* pRecord,
                           int nArg4);                                      // 3
    // CTJ_SpecialTradeKeeper::vf08 (0x651A30): the time adds up in +0C; every 10 seconds a job
    // ID 1 ends (0) once the TimeToKeep is reached, else 10 is taken off; 1.
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_SpecialTradeKeeper::vf10 (0x651880): slot 9, then back to g_TJSpecialTradeKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_SpecialTradeKeeper::vf12 (0x651970): job ID 1 sends 0x320C {7, the seconds to the
    // TimeToKeep} to the owner (1); job ID 0 nothing (1); another asserts (0).
    virtual INT_PTR Start();                                                   // 12
};

C_ASSERT(sizeof(CTJ_SpecialTradeKeeper) == 0x14);

extern CChunkAllocatorST<CTJ_SpecialTradeKeeper> g_TJSpecialTradeKeeperPool;   // 0xD15B18

// 0x651870 (the ICF thunk of CreateJob's category 7): a job from the pool.
CTimedJob* TJ_SpecialTradeKeeper_PoolAlloc();
