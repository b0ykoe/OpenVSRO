#pragma once

#include <winsock2.h>
#include <windows.h>

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/TimedJob.h"

class CCompositeItemWork;

// ---------------------------------------------------------------------------------------------
// CTJ_CompositeItemKeeper (vftable 0xB050FC, 16 slots, 0x18 bytes; ctor 0x650520; pool 0xD15C98,
// category 5): a timed composite item of a player (a limited use item, a buff item, a character
// status buff or a limited quest). The record's Data1 is the four-character kind of the work
// (slot 15 creates it); the work (m_pWork) gets the elapsed time while the record's TimeToKeep
// (an absolute time) is not reached. CTJ_CompositeItemKeeperForPet inherits slots 3, 8, 9 and 12.

// The kinds of the works (the record's Data1, slot 15).
enum
{
    COMPOSITE_WORK_BUFF_CHAR_STATUS = 0x42435331,   // 'BCS1' CBuffCharacterStatus
    COMPOSITE_WORK_BUFF_ITEM        = 0x42464931,   // 'BFI1' CBuffItem
    COMPOSITE_WORK_USED_ITEM_LIMIT  = 0x55494C31,   // 'UIL1' CUsedItemLimit
    COMPOSITE_WORK_USED_QUEST_LIMIT = 0x55514C31,   // 'UQL1' CUsedQuestLimit
};

class CTJ_CompositeItemKeeper : public CTimedJob
{
public:
    // CTJ_CompositeItemKeeper::ctor (0x650520): the base, then no work.
    CTJ_CompositeItemKeeper();
    // The vector deleting destructor 0x65C470 (inline in the ledgers): CTimedJob's only.
    virtual ~CTJ_CompositeItemKeeper() {}                                   // 0

    // Slot 1 (j_CTimedJob::vf01 0x654EA0, a jump to CTimedJob's slot 1): inherited.

    // CTJ_CompositeItemKeeper::vf03 (0x654D50): CTimedJob's slot 3 with 0 as the fourth
    // argument; when it works the work of the record's Data1 (slot 15, asserted to be the first
    // one) is created and gets the job. 1, or the base's 0.
    virtual int Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner, ITimedJobCommonData* pRecord,
                           int nArg4);                                      // 3
    // CTJ_CompositeItemKeeper::vf08 (0x654DF0): before the record's TimeToKeep the elapsed time
    // goes to +0C and to the work (slot 2); 1. From then on the work ends (slot 4), the item log
    // 123 of the record goes to the manager (slot 5) and the job ends; 0.
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_CompositeItemKeeper::vf09 (0x654EB0): the work is reset (slot 3) and deleted, then
    // CTimedJob's slot 9 (a tail jump).
    virtual void Clear();                                                   // 9
    // CTJ_CompositeItemKeeper::vf10 (0x654C00): slot 9, then back to g_TJCompositeItemKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_CompositeItemKeeper::vf12 (0x654DB0): the work (asserted) starts (slot 1). TRUE
    // while time(0) < TimeToKeep.
    virtual INT_PTR Start();                                                   // 12
    // CTJ_CompositeItemKeeper::vf15 (0x654C40): a new work of the kind (operator new); an
    // unknown kind asserts. NULL then or when new fails.
    virtual CCompositeItemWork* CreateWork(DWORD dwKind);                   // 15

public:
    CCompositeItemWork* m_pWork;    // +14
};

C_ASSERT(FIELD_OFFSET(CTJ_CompositeItemKeeper, m_pWork) == 0x14);
C_ASSERT(sizeof(CTJ_CompositeItemKeeper) == 0x18);

// The pool of the composite item keepers (0xD15C98; the dynamic initializer 0x657D80 passes no
// init function and 500 items per block, the name as in the sibling pools; defined in
// TJ_CompositeItemKeeper.cpp; CTimedJobManager::CreateJob reaches Alloc through the ICF thunk
// 0x654BF0).
extern CChunkAllocatorST<CTJ_CompositeItemKeeper> g_TJCompositeItemKeeperPool;
