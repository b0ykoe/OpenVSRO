#pragma once

#include "BSLib/ChunkAllocator.h"
#include "SR_GameServer/TimedJob.h"

// CTJ_NoneSkillExpDateJob (vftable 0xB04F7C, 15 slots, 0x20 bytes; ctor 0x6501B0; pool 0xD15AB8,
// category 4): an item time limit of a player that is no skill (the record's JobID, TimeToKeep
// an absolute time, Data1). Start announces it (0x3209), Update reports the time left every
// m_dwInterval seconds (0x320A) and the end (0x320B). Chunk 76.
class CTJ_NoneSkillExpDateJob : public CTimedJob
{
public:
    // CTJ_NoneSkillExpDateJob::ctor (0x6501B0): CTimedJob's constructor, then the vftable,
    // m_bActive 1 and m_dwInterval 3600 (m_fTick is left as the pool gave it).
    CTJ_NoneSkillExpDateJob();

    // CTJ_NoneSkillExpDateJob::vf08 (0x6516A0): while now (unsigned) is not past the
    // TimeToKeep the time adds up in m_fTick; past m_dwInterval (as a float) the interval is
    // taken off and 0x320A {JobID, the seconds left, Data1} goes to the owner. Past the
    // TimeToKeep m_bActive becomes 0 and 0x320B {JobID, Data1} goes out. Returns m_bActive.
    virtual int Update(float fElapsed);                                     // 8
    // CTJ_NoneSkillExpDateJob::vf09 (0x651590): CTimedJob's slot 9, then m_fTick 0.
    virtual void Clear();                                                   // 9
    // CTJ_NoneSkillExpDateJob::vf10 (0x651550): slot 9, then back to
    // g_TJNoneSkillExpDateJobPool.
    virtual void __stdcall ReturnToPool();                                  // 10
    // CTJ_NoneSkillExpDateJob::vf12 (0x6515A0): m_fTick 0; past the TimeToKeep m_bActive 0
    // (1). Else 0x3209 {JobID, the seconds left, Data1}; a JobID other than 0 asserts and the
    // packet is released unsent (0), JobID 0 sets m_dwInterval 3600 and m_bActive 1 and sends
    // it (1). Without a packet only the states change.
    virtual INT_PTR Start();                                                   // 12

    // sub_6517F0 (__stdcall job): the seconds from now to the TimeToKeep, 0 when it is not in
    // the future (CDateTime / CTimeSpan).
    int GetRemainSeconds();

public:
    DWORD   m_bActive;      // +14 1 after the ctor
    float   m_fTick;        // +18
    DWORD   m_dwInterval;   // +1C 3600
};

C_ASSERT(FIELD_OFFSET(CTJ_NoneSkillExpDateJob, m_bActive) == 0x14);

C_ASSERT(sizeof(CTJ_NoneSkillExpDateJob) == 0x20);

extern CChunkAllocatorST<CTJ_NoneSkillExpDateJob> g_TJNoneSkillExpDateJobPool;    // 0xD15AB8

// 0x651540 (the ICF thunk of CreateJob's category 4): a job from the pool.
CTimedJob* TJ_NoneSkillExpDateJob_PoolAlloc();
