#pragma once

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/TimedJob.h"

// CTJ_OpenMarketTicketKeeper (vftable 0xB05234, 0x14 bytes; ctor 0x650790; pool 0xD15D58,
// category 11): the open market ticket of a player (the record's JobID is the service's RefID).
// Chunk 67.
class CTJ_OpenMarketTicketKeeper : public CTimedJob
{
public:
    // CTJ_OpenMarketTicketKeeper::ctor (0x650790): CTimedJob's constructor, then the vftable.
    CTJ_OpenMarketTicketKeeper();

    // CTJ_OpenMarketTicketKeeper::vf03 (0x655510): a NULL manager, owner or record is logged
    // ("CTJ_OpenMarketTicketKeeper::Create() Parameter has NULL Pointer") and asserted: 0;
    // else CTimedJob's slot 3 with 0 (its result as a BOOL).
    virtual int Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner, ITimedJobCommonData* pRecord,
                           int nArg4);                                      // 3
    // CTJ_OpenMarketTicketKeeper::vf08 (0x6555F0): before the TimeToKeep (unsigned) the time
    // adds up in +0C: 1; then End: 0 when it worked, else 1.
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_OpenMarketTicketKeeper::vf10 (0x6554D0): slot 9, then back to
    // g_TJOpenMarketTicketKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_OpenMarketTicketKeeper::vf12 (0x655560): 0x3530 {job ID, seconds left} to the owner;
    // FALSE without a message.
    virtual INT_PTR Start();                                                   // 12

    // sub_655670 (job in esi): the ticket ends: the open market goods of the service and the
    // owner's JID are updated (COpenMarketMgr::UpdateOpenMarketGoods), 0x3532 {job ID} to the
    // owner (asserted when none is allocated), the item log 0xA9 of the record; 1. 0 (asserted)
    // without an owner.
    int End();
};

C_ASSERT(sizeof(CTJ_OpenMarketTicketKeeper) == 0x14);

extern CChunkAllocatorST<CTJ_OpenMarketTicketKeeper> g_TJOpenMarketTicketKeeperPool; // 0xD15D58

// 0x6554C0 (the ICF thunk of CreateJob's category 11): a job from the pool.
CTimedJob* TJ_OpenMarketTicketKeeper_PoolAlloc();
