#pragma once

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/TimedJob.h"

// ---------------------------------------------------------------------------------------------
// CTJ_PenaltyKeeper (vftable 0xB0504C, 19 slots, 0x18 bytes; ctor 0x6503C0, dtor 0x650420; pool
// 0xD15B88): the timed penalties of a player by the record's JobID: 0 the PK penalty (the
// TotalPK goes down by one every 172800 seconds (two days) of the penalty time; Data1 keeps the
// packed start time), 1 .. 5 and 7 .. 10 timed states that end at the record's TimeToKeep (an
// absolute time; 3 .. 5 are reported to the player as 0x320C). JobID 6 and others assert.

class CTJ_PenaltyKeeper : public CTimedJob
{
public:
    // CTJ_PenaltyKeeper::ctor (0x6503C0): m_bActive 1.
    CTJ_PenaltyKeeper();
    // sub_650420 (the eh vector destructor of the pool): CTimedJob's destructor only.
    virtual ~CTJ_PenaltyKeeper();                                           // 0

    // CTJ_PenaltyKeeper::vf01 (0x652300): JobID 0 stores the packed local time in Data1 first;
    // then CTimedJob's slot 1 (another JobID asserts before it).
    virtual INT_PTR BuildSaveQuery(std::string* pstrQuery);                 // 1
    // CTJ_PenaltyKeeper::vf03 (0x651B20): CTimedJob's slot 3 (with 0), then by JobID: 0 needs
    // a player owner (asserted, 0) and stops the job (logged) while the player still has PK
    // penalty points; with bNew 1 the others get the TimeToKeep now + 3 days (1), 7 days (2),
    // the record's TimeToKeep seconds (3 .. 5), 7 days (7), 1 day (8, 9) or 3 days (10).
    // Returns the base's 0, 1, or 0 after an assert for an unknown JobID.
    virtual int Initialize(CTimedJobManager* pMgr, CGObjChar* pOwner, ITimedJobCommonData* pRecord,
                           int bNew);                                       // 3
    // CTJ_PenaltyKeeper::vf08 (0x652080)
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_PenaltyKeeper::vf10 (0x651AE0): slot 9, then back to g_TJPenaltyKeeperPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_PenaltyKeeper::vf12 (0x651D30): FALSE (asserted) for an unknown JobID, else TRUE.
    virtual INT_PTR Start();                                                   // 12
    // CTJ_PenaltyKeeper::vf13 (0x652220): with a manager, JobID 0 registers the job for the PK
    // state changes (CTimedJobManager::RegisterPKStateJob); an unknown JobID asserts.
    virtual void OnInitialized();                                           // 13
    // CTJ_PenaltyKeeper::vf14 (0x652270): JobID 0, kind 7 with the state 2 (the low byte): the
    // job stops while the player has PK penalty points, else "kek! PenaltyKeeper State Error".
    virtual void OnOwnerStateChanged(int nKind, int nValue);                // 14
    // CTJ_PenaltyKeeper::vf15 .. vf18 (0x652390 .. 0x652430): the TotalPK (sign-extended) and
    // the PKPenaltyPoint of the owner's record, CGObjPC::ClearPK and CGObjPC::OffsetTotalPK;
    // an owner that is not a player asserts (0).
    virtual int GetTotalPK();                                               // 15
    virtual void ClearPK(BOOL bSave);                                       // 16
    virtual int OffsetTotalPK(int nAmount, BOOL bSave);                     // 17
    virtual int GetPKPenaltyPoint();                                        // 18

public:
    DWORD   m_bActive;      // +14 1 after the ctor; 0 stops the job
};

C_ASSERT(FIELD_OFFSET(CTJ_PenaltyKeeper, m_bActive) == 0x14);

C_ASSERT(sizeof(CTJ_PenaltyKeeper) == 0x18);

// The pool of the penalty keepers (0xD15B78, the free-list limit 0xD15B88 that Free tests; the
// dynamic initializer 0x6576C0 passes no init function, 500 items per block and the name
// "CTJ_PenaltyKeeper"; defined in TJ_PenaltyKeeper.cpp; the AllocItemBlock body 0x65AB70 is the
// template's).
extern CChunkAllocatorST<CTJ_PenaltyKeeper> g_TJPenaltyKeeperPool;
